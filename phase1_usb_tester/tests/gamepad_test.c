/* Optional RPCS3 test. The tester owns the display and the actual
   ps3pad_read function. Input sources, launch request, system views
   and title are fixtures. There is no stub for a controller or the LDD service. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <lv2/systime.h>
#include <usb/usb.h>
#include <io/mouse.h>
#include "pad.h"
#include "session.h"
#include "diagnostics.h"
#include "hid.h"
#include "usb_fixture.h"

void log_event(const char *fmt, ...) {
    FILE *file = fopen("/dev_hdd0/tmp/gpad.log", "a");
    if (!file) exit(21);
    va_list args;
    va_start(args, fmt);
    vfprintf(file, fmt, args);
    va_end(args);
    fputs("\n", file);
    fclose(file);
}

static Session s;
static int frame, failures;
enum { FRAMES = 6 };
enum { XMB, GAME, RAW, HID, END };
static int route;
static const struct Sample {
    unsigned key, mods;
    const char *name;
    unsigned buttons, lx, ly;
} samples[] = {
    {0, 0, "idle", 0, 128, 128},
    {KB_RAWKEY_W, 0, "W", 0, 128, 0},
    {0, 0, "W up", 0, 128, 128},
    {0, 2, "L Shift", BUTTON_CROSS, 128, 128},
    {0, 0, "release", 0, 128, 128},
    {0, 1, "L Ctrl", BUTTON_L3, 128, 128},
    {0, 4, "L Alt", BUTTON_DOWN, 128, 128},
    {KB_RAWKEY_D, 2, "D+Shift", BUTTON_CROSS, 255, 128},
    {KB_RAWKEY_A, 0, "A", 0, 0, 128},
    {KB_RAWKEY_S, 0, "S", 0, 128, 255},
    {0, 0, "neutral", 0, 128, 128},
    {0, 32, "R Shift", BUTTON_CROSS, 128, 128},
    {0, 16, "R Ctrl", BUTTON_L3, 128, 128},
    {0, 64, "R Alt", BUTTON_DOWN, 128, 128},
    {0, 0, "release", 0, 128, 128}
};
enum { COUNT = sizeof(samples) / sizeof(samples[0]) };
static const struct Sample *sample;

s32 __wrap_ioKbRead(u32 port, KbData *data) {
    assert(port == 0);
    data->nb_keycode = 1;
    data->keycode[0] = sample->key;
    data->mkey._KbMkeyU.mkeys = sample->mods;
    return 0;
}
/* Simulate the VSH request and a keyboard delivering packets even
   with the system flag set. No button data is substituted on readback. */
int km_read(const char *path, void *buf, unsigned size) {
    if (!strcmp(path, KM_TEST_FILE) && size == 1) {
        *(uint8_t *)buf = KM_LIVE_ARMED;
        return 1;
    }
    if (!strcmp(path, KM_PING_FILE) && size == sizeof(uint64_t)) {
        *(uint64_t *)buf = sysGetSystemTime() + 1;
        return 1;
    }
    return 0;
}
int km_write(const char *path, const void *buf, unsigned size) { return 1; }
s32 __wrap_ioKbGetInfo(KbInfo *i) { i->status[0] = i->connected = i->info = 1; return 0; }
s32 __wrap_ioKbGetConfiguration(u32 p, KbConfig *c) {
    c->codetype = KB_CODETYPE_ASCII;
    c->rmode = KB_RMODE_INPUTCHAR;
    return 0;
}
s32 __wrap_ioKbSetReadMode(u32 p, KbRmode m) { return 0; }
s32 __wrap_ioKbSetCodeType(u32 p, KbCodeType t) { return 0; }
s32 __wrap_ioMouseGetInfo(mouseInfo *i) { i->connected = 0; return 0; }
int game_views(void) {
    return route == XMB ? VIEW_XMB | VIEW_EXPLORE :
           route == GAME ? VIEW_DIALOG | ((frame / FRAMES) % 2 ? VIEW_XMB : 0) : 0;
}
int game_title(TitleId id) { strcpy(id, KM_TEST_ID); return 1; }
void game_notice(const char *msg) { log_event("%s", msg); }
extern unsigned __real_ps3pad_read(void);

unsigned __wrap_ps3pad_read(void) {
    static const char *const names[] = { "XMB", "GAME", "RAW", "F8 HID" };
    route = frame / (COUNT * FRAMES);
    sample = &samples[(frame / FRAMES) % COUNT];
    if (!frame) {
        log_event("GMPADTEST + KM " KM_VERSION " / simulated USB, RPCS3 pad API");
#ifdef KM_LIVE_ONLY
        live_begin(&s);
#else
        reply_to_launcher(&s);
#endif
        assert(s.usb_mode == USB_LIVE);
        for (int i = 0; i < 300 && !s.output.ready && !s.output.failed; i++) {
            session_step(&s, 0);
            usleep(10000);
        }
        if (!s.output.ready) exit(22);
        if (s.output.port != 0) {
            log_event("P1 occupied, LDD assigned P%d. Free P1 and retry.", s.output.port + 1);
            virtual_close(&s.output);
            exit(23);
        }
    }
    if (route == END) {
        hid_end();
#ifdef KM_LIVE_ONLY
        static const struct Sample stop = { .key = KB_RAWKEY_F12 };
        sample = &stop;
        assert(session_step(&s, 99) == 0 && s.disabled && !s.active);
        log_event("USB live F12 stop OK");
#else
        session_stop(&s);
#endif
        log_event("GamePad Test complete, samples=%d frames=%d failures=%d", END * COUNT, frame, failures);
        exit(failures ? 2 : 0);
    }
    if (route == HID) {
        if (frame == HID * COUNT * FRAMES) {
            s.hid_start = sysGetSystemTime() - 2000000;
            hid_step(&s);
            assert(s.hid_state == HID_WAIT && driver && !driver->probe(9) && !driver->attach(9));
        }
        packet[0] = sample->mods;
        packet[2] = sample->key;
        hid_step(&s);
    } else {
        Profile profile = defaults;
        if (sample->mods & 0x70) {
            /* Right-hand assignments are explicit in normal profiles. */
            profile.key[CROSS] = KEY_RSHIFT;
            profile.key[L3] = KEY_RCTRL;
            profile.key[DP_DOWN] = KEY_RALT;
        }
        if (route == RAW) {
            assert(keyboard_report(&s.input, 0));
            Pad pad;
            map_pad(&pad, &profile, &s.input);
            virtual_send(&s.output, &pad);
        } else {
            int handle = s.output.handle;
#ifndef KM_LIVE_ONLY
            s.profiles[0] = profile;
#endif
            session_step(&s, route == XMB ? 0 : 99);
            assert(s.output.handle == handle && s.output.port == 0 && !s.output.failed);
        }
    }
    usleep(12500);
    unsigned value = __real_ps3pad_read();
    if (frame % FRAMES == FRAMES - 1) {
        unsigned buttons = sample->buttons, lx = sample->lx, ly = sample->ly;
        if (route == XMB) {
            if (sample->key == KB_RAWKEY_W) buttons |= BUTTON_UP;
            if (sample->key == KB_RAWKEY_A) buttons |= BUTTON_LEFT;
            if (sample->key == KB_RAWKEY_S) buttons |= BUTTON_DOWN;
            if (sample->key == KB_RAWKEY_D) buttons |= BUTTON_RIGHT;
            lx = ly = 128;
        }
        int ok = pad_alive && padinfo.status[0] && value == buttons &&
            old_pad == buttons && paddata.button[6] == lx && paddata.button[7] == ly;
        if (!ok) ++failures;
        log_event("%s %-6s %-8s P1=%d len=%d old_pad=%04X axes=%d,%d",
                  ok ? "PASS" : "FAIL", names[route], sample->name,
                  !!padinfo.status[0], paddata.len, old_pad, (int)paddata.button[6]-128,
                  (int)paddata.button[7]-128);
    }
    ++frame;
    return value;
}
