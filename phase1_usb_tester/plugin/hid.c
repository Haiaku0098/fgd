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
    int active, device, claimed, transfer; /* shared via atomic operations only */
    unsigned probes, observations;
    uint32_t usb_id;
    uint8_t config, interface;
    int owned, registered, pipe, step;
    int result, count;
    unsigned error;
    int64_t started, submitted;
    int ready, moved;
    Pad latest;
    int64_t received;
    usbDeviceRequest request;
    unsigned char data[8] __attribute__((aligned(128)));
} h = { .device = NO_DEVICE, .pipe = -1 };

#define LOAD(field) __atomic_load_n(&h.field, __ATOMIC_ACQUIRE)
#define SAVE(field, value) __atomic_store_n(&h.field, (value), __ATOMIC_RELEASE)

enum { BAD_DESCRIPTOR = 1, MIXED = 2, NOT_BOOT = 4, OFFERED = 8, ATTACH_FAILED = 16 };
typedef struct { uint8_t config, interface; } BootKeyboard;

/* Only accept HID-only configurations. A wired keyboard can share its
   USB device with media controls, a touchpad, or a second HID collection.
   Scan the default interfaces by descriptor, not by their array order. */
static unsigned find_keyboard(s32 id, BootKeyboard *out) {
    enum { MAX_INTERFACES = 16 };
    usbConfigDescriptor *cfg = usbScanStaticDescriptor(id, NULL, USB_DESCRIPTOR_TYPE_CONFIG);
    if (!cfg || cfg->bLength < 9 || !cfg->bConfigurationValue ||
        !cfg->bNumInterfaces || cfg->bNumInterfaces > MAX_INTERFACES) return BAD_DESCRIPTOR;
    uint8_t seen[MAX_INTERFACES];
    unsigned n = 0;
    void *pos = NULL;
    for (unsigned scan = 0; n < cfg->bNumInterfaces && scan < 2 * MAX_INTERFACES; ++scan) {
        usbInterfaceDescriptor *it = usbScanStaticDescriptor(id, pos, USB_DESCRIPTOR_TYPE_INTERFACE);
        if (!it || it == pos || it->bLength < 9) return BAD_DESCRIPTOR;
        if (it->bInterfaceClass != USB_CLASS_HID) return MIXED;
        pos = it;
        if (it->bAlternateSetting) continue;
        for (unsigned j = 0; j < n; ++j)
            if (seen[j] == it->bInterfaceNumber) return BAD_DESCRIPTOR;
        seen[n++] = it->bInterfaceNumber;
        if (!out->config && it->bNumEndpoints && it->bInterfaceSubClass == 1 &&
            it->bInterfaceProtocol == 1) {
            out->config = cfg->bConfigurationValue;
            out->interface = it->bInterfaceNumber;
        }
    }
    if (n != cfg->bNumInterfaces) return BAD_DESCRIPTOR;
    return out->config ? OFFERED : NOT_BOOT;
}

static s32 probe(s32 id) {
    if (!LOAD(active) || LOAD(device) != NO_DEVICE || id < 0) return USB_PROBE_FAILED;
    BootKeyboard kb = {0};
    unsigned state = find_keyboard(id, &kb);
    __atomic_add_fetch(&h.probes, 1, __ATOMIC_RELAXED);
    __atomic_fetch_or(&h.observations, state, __ATOMIC_RELEASE);
    return state == OFFERED ? USB_PROBE_SUCCEEDED : USB_PROBE_FAILED;
}

static s32 attach(s32 id) {
    if (!LOAD(active) || LOAD(device) != NO_DEVICE || id < 0) return USB_ATTACH_FAILED;
    BootKeyboard kb = {0};
    if (find_keyboard(id, &kb) != OFFERED) {
        __atomic_fetch_or(&h.observations, ATTACH_FAILED, __ATOMIC_RELEASE);
        return USB_ATTACH_FAILED;
    }
    /* Publish the interface and configuration only for the winning device. */
    if (__atomic_exchange_n(&h.claimed, 1, __ATOMIC_ACQ_REL)) return USB_ATTACH_FAILED;
    h.config = kb.config;
    h.interface = kb.interface;
    SAVE(device, id);
    return USB_ATTACH_SUCCEEDED;
}

/* Multiple devices can be offered. Report the most relevant result,
   not the last event (which might simply be the user's flash drive). */
char hid_reason(void) {
    unsigned seen = LOAD(observations);
    if (seen & ATTACH_FAILED) return 'F';
    if (seen & OFFERED) return 'E';
    if (seen & NOT_BOOT) return 'D';
    if (seen & MIXED) return 'C';
    if (seen & BAD_DESCRIPTOR) return 'B';
    return 'A';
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
extern s32 usbRegisterExtraLddEx(HidOps32 *ops, u16 vendor, u16 product);
extern s32 usbUnregisterExtraLddEx(HidOps32 *ops);
static HidOps32 ops;
static int register_driver(void) {
    ops.name = __get_addr32("km_boot_test");
    ops.probe = (u32)__get_opd32(probe);
    ops.attach = (u32)__get_opd32(attach);
    ops.detach = (u32)__get_opd32(detach);
    return h.usb_id ? usbRegisterExtraLddEx(&ops, h.usb_id >> 16, (u16)h.usb_id) :
                      usbRegisterLddEx(&ops);
}
static int unregister_driver(void) {
    return h.usb_id ? usbUnregisterExtraLddEx(&ops) : usbUnregisterLddEx(&ops);
}
#else
static usbLddOps ops = { "km_boot_test", probe, attach, detach };
static int register_driver(void) {
    return h.usb_id ? usbRegisterExtraLdd(&ops, h.usb_id >> 16, (u16)h.usb_id) :
                      usbRegisterLdd(&ops);
}
static int unregister_driver(void) {
    return h.usb_id ? usbUnregisterExtraLdd(&ops) : usbUnregisterLdd(&ops);
}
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
    neutral_pad(&h.latest);
    if (LOAD(transfer) != PENDING) memset(h.data, 0, sizeof(h.data));
}

unsigned hid_error(void) { return h.error; }

static HidStatus fail(unsigned error) {
    h.error = error;
    log_event("HID step=%d error=%08X", h.step, h.error);
    hid_end();
    return HID_ERROR;
}

HidStatus hid_begin(int64_t now, uint32_t usb_id) {
    if (!hid_can_unload() || h.owned) {
        h.error = USB_ERR_LDD_NOT_RELEASED;
        return HID_ERROR;
    }
    memset(&h, 0, sizeof(h));
    h.device = NO_DEVICE;
    h.pipe = -1;
    h.started = now;
    h.usb_id = usb_id;
    int rc = usbInit();
    h.owned = rc == 0;
    if (rc && (unsigned)rc != USB_ERR_ALREADY_INITIALIZED) return fail((unsigned)rc);
    SAVE(active, 1);
    rc = register_driver();
    if (rc) return fail((unsigned)rc);
    h.registered = 1;
    log_event("HID boot driver ready targeted=%d owned=%d", !!h.usb_id, h.owned);
    return HID_WAIT;
}

static int read_controls(Pad *pad) {
    /* These are fixed test buttons independent of the saved profile.
       Drop the entire chord on rollover, including its modifiers. */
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
    pad->ly = (bits & 3) == 1 ? 0 : (bits & 3) == 2 ? 255 : 128;
    pad->lx = (bits & 12) == 4 ? 0 : (bits & 12) == 8 ? 255 : 128;
    pad->down[L3] = !!(h.data[0] & 0x11);
    pad->down[CROSS] = !!(h.data[0] & 0x22);
    pad->down[DP_DOWN] = !!(h.data[0] & 0x44);
    return pad->lx != 128 || pad->ly != 128 || pad->down[L3] ||
           pad->down[CROSS] || pad->down[DP_DOWN];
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
        log_event("HID H4-%c probes=%u flags=%02X", hid_reason(), LOAD(probes), LOAD(observations));
        return HID_NONE;
    }
    if (h.step == WAIT_DEVICE) {
        log_event("HID boot config=%u interface=%u", h.config, h.interface);
        h.pipe = usbOpenPipe(id, NULL);
        if (h.pipe < 0) return fail((unsigned)h.pipe);
        h.step = CONFIGURE;
    }
    if (LOAD(transfer) == PENDING) {
        if (now - h.submitted > 750000) return fail(USB_ERR_IOREQ_NOT_RELEASED);
        /* One late transfer must not pulse a held key off and on. Limit
           reuse to 40 ms and never repeat it after detach or menu entry. */
        if (h.ready && now - h.received <= 40000 && LOAD(device) == id) *pad = h.latest;
        return h.moved ? HID_MOVED : h.ready ? HID_READY : HID_WAIT;
    }
    if (LOAD(transfer) == COMPLETE) {
        SAVE(transfer, IDLE);
        if (h.result) return fail((unsigned)h.result);
        if (h.step < READ_STATE) ++h.step;
        else {
            if (h.count != 8) { hid_end(); return HID_BAD; }
            if (read_controls(pad)) h.moved = 1;
            memset(h.data, 0, sizeof(h.data));
            h.ready = 1;
            h.latest = *pad;
            h.received = now;
        }
    }
    /* SET_CONFIGURATION is device-wide. SET_PROTOCOL and GET_REPORT
       must address the keyboard interface selected during attachment. */
    h.request = h.step == CONFIGURE ? (usbDeviceRequest){0x00, 9, h.config, 0, 0} :
                h.step == BOOT_PROTOCOL ? (usbDeviceRequest){0x21, 11, 0, h.interface, 0} :
                                         (usbDeviceRequest){0xa1, 1, 0x0100, h.interface, 8};
    h.submitted = now;
    SAVE(transfer, PENDING);
    int rc = usbControlTransfer(h.pipe, &h.request, h.step == READ_STATE ? h.data : NULL, done, NULL);
    if (rc) { SAVE(transfer, IDLE); neutral_pad(pad); return fail((unsigned)rc); }
    if (LOAD(device) == REMOVED) { neutral_pad(pad); hid_end(); return HID_LEFT; }
    return h.moved ? HID_MOVED : h.ready ? HID_READY : HID_WAIT;
}
