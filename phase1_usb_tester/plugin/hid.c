/* Explicit, short Gamepad Test experiment. No device enumeration outside
   the driver's own probe, no reset, no ownership changes, no text output.
   All policy and gamepad output stay on the session thread. */
#include "hid.h"
#include "diagnostics.h"
#include <string.h>
#include <ppu-types.h>
#ifndef __PPU__
/* Host simulator has no PPU function descriptors. */
#undef ATTRIBUTE_PRXPTR
#define ATTRIBUTE_PRXPTR
#define __PPU_ASM_H__
#endif
#include <usb/usb.h>

enum { NO_DEVICE = -1, REMOVED = -2 };
enum { WAIT_DEVICE, CONFIGURE, BOOT_PROTOCOL, READ_STATE };
enum { IDLE, PENDING, COMPLETE };

static struct {
    int active, device, transfer; /* shared via atomic operations only */
    int owned, registered, pipe, step;
    int result, count;
    unsigned error;
    int64_t started, submitted;
    int ready, moved;
    usbDeviceRequest request;
    unsigned char data[8] __attribute__((aligned(128)));
} h = { .device = NO_DEVICE, .pipe = -1 };

#define LOAD(field) __atomic_load_n(&h.field, __ATOMIC_ACQUIRE)
#define SAVE(field, value) __atomic_store_n(&h.field, (value), __ATOMIC_RELEASE)

static s32 probe(s32 id) {
    if (!LOAD(active) || LOAD(device) != NO_DEVICE || id < 0) return USB_PROBE_FAILED;
    usbConfigDescriptor *cfg = usbScanStaticDescriptor(id, NULL, USB_DESCRIPTOR_TYPE_CONFIG);
    if (!cfg || cfg->bLength < 9 || cfg->bConfigurationValue != 1 ||
        !cfg->bNumInterfaces || cfg->bNumInterfaces > 4) return USB_PROBE_FAILED;
    /* A boot keyboard must be interface zero. A second HID interface for
       media buttons is common. Reject mixed devices and boot mice. */
    void *pos = cfg;
    for (int i = 0; i < cfg->bNumInterfaces; i++) {
        usbInterfaceDescriptor *it = usbScanStaticDescriptor(id, pos, USB_DESCRIPTOR_TYPE_INTERFACE);
        if (!it || it == pos || it->bLength < 9 || it->bInterfaceNumber != i ||
            it->bAlternateSetting || it->bInterfaceClass != USB_CLASS_HID ||
            !it->bNumEndpoints) return USB_PROBE_FAILED;
        if (i == 0 && (it->bInterfaceSubClass != 1 || it->bInterfaceProtocol != 1))
            return USB_PROBE_FAILED;
        if (i && it->bInterfaceProtocol != 0) return USB_PROBE_FAILED;
        pos = it;
    }
    return USB_PROBE_SUCCEEDED;
}

static s32 attach(s32 id) {
    int vacant = NO_DEVICE;
    if (probe(id) || !__atomic_compare_exchange_n(&h.device, &vacant, id, 0,
                                                  __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return USB_ATTACH_FAILED;
    return USB_ATTACH_SUCCEEDED;
}

static s32 detach(s32 id) {
    int old = id;
    __atomic_compare_exchange_n(&h.device, &old, REMOVED, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    return USB_DETACH_SUCCEEDED;
}

/* Keep both the name and 32-bit callback descriptors alive across
   registration and unregistration, including asynchronous hotplug. */
#if defined(__PPU__) && !defined(KM_HID_MOCK)
typedef struct { u32 name, probe, attach, detach; } HidOps32;
extern s32 usbRegisterLddEx(HidOps32 *ops);
extern s32 usbUnregisterLddEx(HidOps32 *ops);
static HidOps32 ops;
static int register_driver(void) {
    ops.name = __get_addr32("km_boot_test");
    ops.probe = (u32)__get_opd32(probe);
    ops.attach = (u32)__get_opd32(attach);
    ops.detach = (u32)__get_opd32(detach);
    return usbRegisterLddEx(&ops);
}
static int unregister_driver(void) { return usbUnregisterLddEx(&ops); }
#else
static usbLddOps ops = { "km_boot_test", probe, attach, detach };
static int register_driver(void) { return usbRegisterLdd(&ops); }
static int unregister_driver(void) { return usbUnregisterLdd(&ops); }
#endif

/* One control request at a time. A callback never submits more I/O.
   The static buffer is not reused while cancellation is outstanding. */
static void done(s32 result, s32 count, void *arg) {
    (void)arg;
    h.result = result;
    h.count = count;
    SAVE(transfer, COMPLETE);
}

int hid_can_unload(void) {
    return !h.registered && !LOAD(active) && LOAD(transfer) != PENDING;
}

void hid_end(void) {
    SAVE(active, 0);
    if (h.pipe >= 0) {
        int rc = usbClosePipe(h.pipe);
        if (rc) log_event("HID close=%08X", (unsigned)rc);
        h.pipe = -1;
    }
    if (h.registered) {
        int rc = unregister_driver();
        if (!rc) h.registered = 0;
        else log_event("HID unregister=%08X", (unsigned)rc);
    }
    if (h.owned && hid_can_unload()) {
        int rc = usbEnd();
        if (!rc) h.owned = 0;
        else log_event("HID end=%08X", (unsigned)rc);
    }
    if (LOAD(transfer) != PENDING) memset(h.data, 0, sizeof(h.data));
}

unsigned hid_error(void) { return h.error; }

static HidStatus fail(unsigned error) {
    h.error = error;
    log_event("HID step=%d error=%08X", h.step, h.error);
    hid_end();
    return HID_ERROR;
}

HidStatus hid_begin(int64_t now) {
    if (!hid_can_unload() || h.owned) {
        h.error = USB_ERR_LDD_NOT_RELEASED;
        return HID_ERROR;
    }
    memset(&h, 0, sizeof(h));
    h.device = NO_DEVICE;
    h.pipe = -1;
    h.started = now;
    int rc = usbInit();
    h.owned = rc == 0;
    if (rc && (unsigned)rc != USB_ERR_ALREADY_INITIALIZED) return fail((unsigned)rc);
    SAVE(active, 1);
    rc = register_driver();
    if (rc) return fail((unsigned)rc);
    h.registered = 1;
    log_event("HID boot driver ready");
    return HID_WAIT;
}

static unsigned directions(void) {
    /* Boot protocol reserves byte 1. Discard rollover and malformed
       reports. Convert only the four directions. Never retain a key list. */
    unsigned bits = 0;
    if (h.data[1]) return 0;
    for (int i = 2; i < 8; i++) {
        int key = h.data[i];
        if (key > 0 && key < 4) return 0;
        if (key == 0x1a) bits |= 1; /* W */
        if (key == 0x16) bits |= 2; /* S */
        if (key == 0x04) bits |= 4; /* A */
        if (key == 0x07) bits |= 8; /* D */
    }
    return bits;
}

HidStatus hid_poll(int64_t now, Pad *pad) {
    neutral_pad(pad);
    if (!LOAD(active)) return HID_IDLE;
    int id = LOAD(device);
    if (id == REMOVED) { hid_end(); return HID_LEFT; }
    if (now - h.started >= 45000000) { hid_end(); return HID_TIMEOUT; }
    if (id == NO_DEVICE) {
        if (now - h.started < 25000000) return HID_WAIT;
        hid_end();
        return HID_NONE;
    }
    if (h.step == WAIT_DEVICE) {
        h.pipe = usbOpenPipe(id, NULL);
        if (h.pipe < 0) return fail((unsigned)h.pipe);
        h.step = CONFIGURE;
    }
    if (LOAD(transfer) == PENDING) {
        if (now - h.submitted > 750000) return fail(USB_ERR_IOREQ_NOT_RELEASED);
        return h.moved ? HID_MOVED : h.ready ? HID_READY : HID_WAIT;
    }
    if (LOAD(transfer) == COMPLETE) {
        SAVE(transfer, IDLE);
        if (h.result) return fail((unsigned)h.result);
        if (h.step < READ_STATE) ++h.step;
        else {
            if (h.count != 8) { hid_end(); return HID_BAD; }
            unsigned d = directions();
            memset(h.data, 0, sizeof(h.data));
            h.ready = 1;
            pad->ly = (d & 3) == 1 ? 0 : (d & 3) == 2 ? 255 : 128;
            pad->lx = (d & 12) == 4 ? 0 : (d & 12) == 8 ? 255 : 128;
            if (pad->lx != 128 || pad->ly != 128) h.moved = 1;
        }
    }
    /* Device configuration 1, boot protocol on interface zero, then
       GET_REPORT(Input, ID 0). The service owns transfer serialization. */
    h.request = h.step == CONFIGURE ? (usbDeviceRequest){0x00, 9, 1, 0, 0} :
                h.step == BOOT_PROTOCOL ? (usbDeviceRequest){0x21, 11, 0, 0, 0} :
                                         (usbDeviceRequest){0xa1, 1, 0x0100, 0, 8};
    h.submitted = now;
    SAVE(transfer, PENDING);
    int rc = usbControlTransfer(h.pipe, &h.request, h.step == READ_STATE ? h.data : NULL, done, NULL);
    if (rc) { SAVE(transfer, IDLE); neutral_pad(pad); return fail((unsigned)rc); }
    if (LOAD(device) == REMOVED) { neutral_pad(pad); hid_end(); return HID_LEFT; }
    return h.moved ? HID_MOVED : h.ready ? HID_READY : HID_WAIT;
}
