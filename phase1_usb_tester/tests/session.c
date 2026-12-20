/* Exercise the same session and profile code that the resident module runs.
   The simulated XMB, keyboard and mouse exist only in this test process. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <io/pad.h>
#include <lv2/systime.h>
#include <io/mouse.h>
#include "session.h"
#include "hid.h"
#ifndef __PPU__
#undef ATTRIBUTE_PRXPTR
#define ATTRIBUTE_PRXPTR
#define __PPU_ASM_H__
#endif
#include <usb/usb.h>
#include "diagnostics.h"
#ifdef __PPU__
#include <sys/process.h>
#include <sys/systime.h>
SYS_PROCESS_PARAM(1001, 0x100000);
int check_running(void) { return 1; }
#endif

static Session session;
static TitleId title;
static int intercepted, present = 1, reads, disconnected;
#ifndef __PPU__
static int insert_error, reject_neutral, registrations, unregistrations, inserts;
static s64 clock_us;
s64 sysGetSystemTime(void) { return clock_us; }
#endif
static int old_mode = KB_RMODE_INPUTCHAR, old_type = KB_CODETYPE_ASCII;
static int key, mods, dx, buttons;
static int menu, empty_packet, read_error, status_code, auto_notice;
static int loaded_views, mouse_blocked, x1, x2;
int game_views(void) { return menu ? VIEW_OSK : loaded_views; }
static padData last;
static struct { char path[96]; unsigned size; unsigned char bytes[96]; } disk[24];

int km_read(const char *path, void *buf, unsigned size) {
#ifdef KM_LIVE_ONLY
    assert(!"USB live must not read files");
#endif
    for (int i = 0; i < 24; ++i) if (!strcmp(disk[i].path, path)) {
        if (size != disk[i].size) return -1;
        memcpy(buf, disk[i].bytes, size);
        return 1;
    }
    return 0;
}

int km_write(const char *path, const void *buf, unsigned size) {
#ifdef KM_LIVE_ONLY
    assert(!"USB live must not write files");
#endif
    assert(size <= sizeof(disk[0].bytes) && strlen(path) < sizeof(disk[0].path));
    for (int i = 0; i < 24; ++i) if (!disk[i].size || !strcmp(path, disk[i].path)) {
        strcpy(disk[i].path, path);
        memcpy(disk[i].bytes, buf, size);
        disk[i].size = size;
        return 1;
    }
    return 0;
}

int game_title(TitleId id) { strcpy(id, title); return !!*id; }
static int port_failures, probes, unknown_notice, kb_blocked, kb_restored, p1_notice, p2_hint;
void game_notice(const char *msg) {
    const char *code = strstr(msg, "| K");
    if (code && code[3] >= '0' && code[3] <= '9') status_code = code[3]-'0';
    if (strstr(msg, "X1 | XMB")) ++x1;
    if (strstr(msg, "X2 | Input XMB")) ++x2;
    if (strstr(msg, "Stik P1 | USB AUTO")) ++auto_notice;
    if (strstr(msg, "Port tak terbaca")) ++unknown_notice;
    if (strstr(msg, "K1 |")) ++kb_blocked;
    if (strstr(msg, "Keyboard siap lagi")) ++kb_restored;
    if (strstr(msg, "Stik P1")) ++p1_notice;
    if (strstr(msg, "Kosongkan P1")) ++p2_hint;
    assert(!strstr(msg, "Stik P0"));
}
static int delay_port(void) { return ++probes <= port_failures; }
#ifdef __PPU__
static int simulate_player_one;
s32 __real_ioPadLddGetPortNo(s32 h);
s32 __wrap_ioPadLddGetPortNo(s32 h) {
    if (simulate_player_one) return 0;
    return delay_port() ? (s32)PAD_ERROR_INVALID_PARAMETER : __real_ioPadLddGetPortNo(h);
}
#endif
#ifndef __PPU__
void log_event(const char *format, ...) { (void)format; }
static int registered, assigned = 1, unregister_error;
s32 ioPadGetInfo2(padInfo2 *p) { p->max = 7; return 0; }
s32 ioPadInit(u32 n) { assert(0); return -1; }
s32 ioPadEnd(void) { assert(0); return -1; }
s32 ioPadLddRegisterController(void) { assert(!registered); ++registrations; registered = 1; return 11; }
s32 ioPadLddGetPortNo(s32 h) { assert(h == 11 && registered);
    return delay_port() ? (s32)PAD_ERROR_INVALID_PARAMETER : assigned; }
s32 ioPadLddUnregisterController(s32 h) {
    assert(registered && h == 11);
    assert(!last.button[0] && !last.button[2] && !last.button[3]);
    for (int i = 4; i < 8; ++i) assert(last.button[i] == 128);
    ++unregistrations;
    registered = 0;
    return unregister_error;
}
u32 ioPadLddDataInsert(s32 h, padData *d) {
    assert(h == 11 && registered);
    ++inserts;
    if (reject_neutral) {
        assert(!d->button[2] && !d->button[3]);
        return PAD_ERROR_INVALID_PARAMETER;
    }
    if (insert_error && d->button[3]) return 1;
    last = *d;
    return 0;
}
#endif

/* PPU uses RPCS3 sys_io with simulated USB input and optional port lookup errors. */
#ifdef __PPU__
#define MOCK(f) __wrap_##f
#else
#define MOCK(f) f
#endif
s32 MOCK(ioKbGetInfo)(KbInfo *i) { i->status[0] = present; i->info = intercepted; return 0; }
s32 MOCK(ioKbInit)(u32 n) { assert(0); return -1; }
s32 MOCK(ioKbEnd)(void) { assert(0); return -1; }
s32 MOCK(ioKbGetConfiguration)(u32 p, KbConfig *cfg) {
    cfg->codetype = old_type; cfg->rmode = old_mode; return 0;
}
s32 MOCK(ioKbSetCodeType)(u32 p, KbCodeType t) { old_type = t; return 0; }
s32 MOCK(ioKbSetReadMode)(u32 p, KbRmode m) { old_mode = m; return 0; }
s32 MOCK(ioKbRead)(u32 p, KbData *d) {
    ++reads;
    assert(!menu && (!intercepted || session.usb_mode) && present && old_mode == KB_RMODE_PACKET && old_type == KB_CODETYPE_RAW);
    if (read_error) return -3;
    d->keycode[0] = key;
    d->nb_keycode = empty_packet ? 0 : 1;
    d->mkey._KbMkeyU.mkeys = mods;
    return 0;
}
s32 MOCK(ioMouseGetInfo)(mouseInfo *i) { i->status[0] = !disconnected; i->info = mouse_blocked; return 0; }
s32 MOCK(ioMouseInit)(u32 n) { assert(0); return -1; }
s32 MOCK(ioMouseEnd)(void) { assert(0); return -1; }
s32 MOCK(ioMouseGetData)(u32 p, mouseData *d) {
    d->update = 1; d->buttons = buttons; d->x_axis = dx; return 0;
}

static void tick(int pid, int k) {
    key = k;
    session_step(&session, pid);
#ifdef __PPU__
    if (session.active && session.output.ready) {
        padData d = {0};
        /* Only the test harness reads the real emulator port for verification. */
        int port = __real_ioPadLddGetPortNo(session.output.handle);
        assert(port >= 0 && port < MAX_PORT_NUM);
        if (ioPadGetData(port, &d) == 0 && d.len >= 8) last = d;
    }
#endif
}

#ifdef KM_LIVE_ONLY
int main(void) {
    /* The temporary module never consumes a launcher request or profile. */
    unsigned char untouched[sizeof(disk)];
    memset(disk, 0xa5, sizeof(disk));
    memcpy(untouched, disk, sizeof(disk));
    intercepted = 1;
    assigned = 0;
    loaded_views = VIEW_XMB | VIEW_EXPLORE;
    live_begin(&session);
    assert(session.usb_mode == USB_LIVE && !session.active);
    tick(0, 0); assert(registered && x1 == 1);
    empty_packet = 1;
    clock_us += 13000000;
    tick(0, KB_RAWKEY_W);
    assert(status_code == 5 && !last.button[2] && !x2);
    clock_us += 77000000;
    assert(!session_step(&session, 0) && !registered && session.disabled);
    assert(old_type == KB_CODETYPE_ASCII && old_mode == KB_RMODE_INPUTCHAR);
    assert(!session_step(&session, 0) && !registered);
    empty_packet = 0;
    live_begin(&session);
    tick(0, 0);
    tick(0, KB_RAWKEY_W);
    assert(x2 == 1 && last.button[2] == PAD_CTRL_UP && last.button[7] == 128);
    clock_us += 95000000;
    tick(0, KB_RAWKEY_S);
    assert(registered && last.button[2] == PAD_CTRL_DOWN);
    tick(0, KB_RAWKEY_HOME); assert(last.button[0] == 1);
    strcpy(title, KM_TEST_ID);
    loaded_views |= VIEW_DIALOG;
    tick(551, 0); tick(551, 0); tick(551, KB_RAWKEY_W);
    assert(registered && registrations == 2 && last.button[7] == 0 && !last.button[2]);
    tick(551, 0); assert(last.button[7] == 128);
    for (int shift = 0; shift <= 4; shift += 4) {
        mods = 1 << shift; tick(551, 0); assert(last.button[2] == PAD_CTRL_L3);
        mods = 2 << shift; tick(551, 0); assert(last.button[3] == PAD_CTRL_CROSS);
        mods = 4 << shift; tick(551, 0); assert(last.button[2] == PAD_CTRL_DOWN);
        mods = 0; tick(551, 0); assert(!last.button[2] && !last.button[3]);
    }
    tick(551, KB_RAWKEY_F11); tick(551, KB_RAWKEY_W);
    assert(last.button[3] == PAD_CTRL_R2);
    menu = 1;
    int before = reads;
    tick(551, KB_RAWKEY_W);
    assert(!last.button[3] && reads == before && old_mode == KB_RMODE_INPUTCHAR);
    menu = 0;
    tick(551, 0); tick(551, KB_RAWKEY_W);
    assert(last.button[3] == PAD_CTRL_R2);
    tick(0, 0); tick(0, KB_RAWKEY_W);
    assert(last.button[2] == PAD_CTRL_UP && registrations == 2);
    tick(0, KB_RAWKEY_F12);
    assert(session.disabled && !registered && unregistrations == 2);
    assert(old_type == KB_CODETYPE_ASCII && old_mode == KB_RMODE_INPUTCHAR);
    assert(!session_step(&session, 0) && !registered);
    live_begin(&session);
    tick(0, 0);
    strcpy(title, "KMUSB0001");
    tick(552, 0);
    assert(!registered && session.disabled);
    live_begin(&session);
    tick(0, 0);
    title[0] = 0;
    for (int n = 0; n < 60; ++n) tick(553, 0);
    assert(!registered && session.disabled && registrations == unregistrations);
    assert(!memcmp(untouched, disk, sizeof(disk)));
    puts("PASS USB live, idle stop, XMB, game, modifiers, OSK, F11, F12, editor, no storage");
    return 0;
}
#else

static void wait_probe(void) {
#ifdef __PPU__
    sysUsleep(105000);
#else
    clock_us += 100000;
#endif
}

static void port_tests(void) {
    int before = reads;
    probes = 0; port_failures = 5;
    tick(5, 0); tick(5, 0);
    assert(session.active && !session.output.ready && reads == before);
    for (int i = 0; i < 4; ++i) { wait_probe(); tick(5, KB_RAWKEY_SPACE); }
    assert(probes == 5 && reads == before);
    wait_probe(); tick(5, 0);
    assert(session.output.ready && session.output.port >= 0 && probes == 6);
    tick(5, KB_RAWKEY_SPACE); assert(last.button[3] == PAD_CTRL_SQUARE);
    tick(0, 0);
    log_event("KM delayed port 80121102, readback OK");

    probes = 0; port_failures = 30;
    tick(6, 0); tick(6, 0);
    for (int i = 0; i < 20; ++i) { wait_probe(); tick(6, 0); }
    assert(probes == 21 && session.output.ready && session.output.port == -1);
    assert(unknown_notice == 1);
    tick(6, KB_RAWKEY_SPACE); assert(last.button[3] == PAD_CTRL_SQUARE);
    tick(0, 0);
    log_event("KM port unavailable, handle-only readback OK");
#ifndef __PPU__
    probes = 0; reject_neutral = 1; port_failures = 100;
    int opens = registrations, reports = inserts;
    tick(7, 0); tick(7, 0);
    for (int i = 0; i < 100; ++i) tick(7, KB_RAWKEY_SPACE);
    assert(probes == 1 && inserts == reports);
    for (int i = 0; i < 23; ++i) { wait_probe(); tick(7, KB_RAWKEY_SPACE); }
    assert(session.retry_ticks && !registered && probes == 21 && unknown_notice == 1);
    assert(registrations == opens + 1 && registrations == unregistrations && inserts == reports + 1);
    for (int i = 0; i < 80; ++i) { wait_probe(); tick(7, KB_RAWKEY_SPACE); }
    assert(session.disabled && !registered && probes == 42 && registrations == opens + 2);
    assert(registrations == unregistrations && inserts == reports + 2);
    unregister_error = -1; probes = 0;
    tick(9, 0); tick(9, 0);
    for (int i = 0; i < 80; ++i) { wait_probe(); tick(9, 0); }
    assert(session.disabled && probes == 21 && registrations == opens + 3);
    unregister_error = 0;
    reports = inserts;
    reject_neutral = 0;
    probes = 0; tick(8, 0); tick(8, 0);
    assert(registered && !session.output.ready);
    tick(0, 0);
    assert(!registered && registrations == unregistrations && inserts == reports);
    probes = 0; reject_neutral = 1; port_failures = 21;
    tick(10, 0); tick(10, 0);
    for (int i = 0; i < 20; ++i) { wait_probe(); tick(10, 0); }
    assert(session.retry_ticks && !registered);
    reject_neutral = 0;
    for (int i = 0; i < 50; ++i) tick(10, 0);
    assert(session.output.ready && registered && probes == 22);
    tick(0, 0);
    puts("PASS LDD delayed 80121102, unknown port, rejection, cancellation and cleanup");
#endif
    port_failures = 0;
}

static void test_analog(void) {
    /* Only the port assignment is simulated. Read from the actual LDD
       port on RPCS3, where the keyboard usually occupies P1. */
#ifdef __PPU__
    simulate_player_one = 1;
#else
    assigned = 0;
#endif
    uint8_t armed = KM_TEST_ARMED, mode = 0;
    assert(km_write(KM_TEST_FILE, &armed, 1));
    strcpy(title, "ABCD12345");
    tick(20, 0); tick(20, 0);
    assert(!session.test && km_read(KM_TEST_FILE, &mode, 1) == 1 && !mode);
    tick(0, 0);
    strcpy(title, KM_TEST_ID);
    assert(km_write(KM_TEST_FILE, &armed, 1));
    int prior = reads;
    intercepted = 1;
    tick(21, 0); tick(21, 0);
    assert(session.test && session.output.port == 0 && last.button[4] == 128);
    const int times[] = { 3100, 5000, 5600, 7400 };
    const int positions[] = { 240, 128, 16, 128 };
    for (int i=0; i<4; ++i) {
        session.start_us = sysGetSystemTime() - times[i]*1000;
        tick(21, KB_RAWKEY_HOME);
        assert(!last.button[0] && !last.button[2] && !last.button[3]);
        assert(last.button[4] == positions[i] && last.button[5] == 128);
        assert(last.button[6] == 128 && last.button[7] == 128);
    }
    assert(!session.test && !session.saw_action && reads == prior);
    intercepted = 0; tick(21, 0); tick(21, KB_RAWKEY_W);
    assert(last.button[7] == 0 && session.saw_action);
    tick(0, 0); tick(22, 0); tick(22, 0);
    assert(!session.test);
    tick(0, 0);
    log_event("KM tester-only RX 240/128/16/128, input recovery, one-shot OK");
#ifdef __PPU__
    simulate_player_one = 0;
#else
    assigned = 1;
    assert(km_write(KM_TEST_FILE, &armed, 1));
    tick(23, 0); tick(23, 0);
    assert(!session.test && last.button[4] == 128);
    tick(0, 0);
    assigned = 0;
    assert(km_write(KM_TEST_FILE, &armed, 1));
    tick(24, 0); tick(24, 0);
    session.start_us = sysGetSystemTime() - 3100000;
    strcpy(title, "ABCD12345");
    tick(24, 0);
    assert(!session.test && last.button[4] == 128);
    tick(0, 0);
    puts("PASS test restricted to GMPADTEST/P1, auto-clear, RX, focus and cancellation");
#endif
}

static void start_usb(int pid) {
    uint8_t mode = KM_USB_ARMED;
    assert(km_write(KM_TEST_FILE, &mode, 1));
    status_code = -1;
    tick(pid, 0); tick(pid, 0);
    assert(session.usb_mode && !session.test && session.output.ready);
    assert(km_read(KM_TEST_FILE, &mode, 1) == 1 && !mode);
    session.usb_start = sysGetSystemTime() - 12500000;
}

static void test_usb(void) {
    strcpy(title, KM_TEST_ID);
    intercepted = 1;
    empty_packet = 1;
    start_usb(30);
    tick(30, KB_RAWKEY_W);
    assert(status_code == 5 && !session.saw_action && last.button[7] == 128);
    assert(session.usb_reads == 2 && !session.usb_packets);
    empty_packet = 0;
    tick(30, KB_RAWKEY_W);
    assert(status_code == 4 && session.saw_action && last.button[7] == 0);
    empty_packet = 1;
    tick(30, KB_RAWKEY_W);
    assert(last.button[7] == 128);
    empty_packet = 0;
    tick(30, KB_RAWKEY_W);
    assert(last.button[7] == 0);
    int before = reads;
    menu = 1;
    tick(30, KB_RAWKEY_W);
    assert(last.button[7] == 128 && reads == before && old_type == KB_CODETYPE_ASCII);
    menu = 0;
    tick(30, KB_RAWKEY_W);
    assert(last.button[7] == 128);
    tick(30, 0); tick(30, KB_RAWKEY_W);
    assert(last.button[7] == 0);
    present = 0; tick(30, KB_RAWKEY_W);
    assert(last.button[7] == 128);
    present = 1; tick(30, 0);
    tick(30, KB_RAWKEY_F11); tick(30, KB_RAWKEY_W);
    assert(session.driving && last.button[3] == PAD_CTRL_R2);
    tick(0, 0);
    before = reads;
    strcpy(title, "ABCD12345");
    tick(31, 0); tick(31, 0); tick(31, KB_RAWKEY_W);
    assert(!session.usb_mode && reads == before && last.button[7] == 128);
    tick(0, 0);
    read_error = 1;
    start_usb(32);
    tick(32, KB_RAWKEY_W);
    assert(status_code == 2 && session.usb_errors == 2 && last.button[7] == 128);
    read_error = 0;
    tick(0, 0);
    menu = 1;
    start_usb(33);
    tick(33, KB_RAWKEY_W);
    assert(status_code == 7 && !session.usb_reads);
    menu = 0;
    tick(0, 0);
    start_usb(34);
    tick(34, KB_RAWKEY_B);
    assert(status_code == 6 && !session.saw_action);
    tick(0, 0);
    strcpy(title, "BLES01807");
    start_usb(35);
    tick(35, KB_RAWKEY_B);
    assert(last.button[3] == PAD_CTRL_CROSS && status_code == 4);
    tick(0, 0);
    intercepted = 0;
    log_event("KM F7 filtered, mapped, neutral, menu, disconnect, one-shot, profile OK");
#ifndef __PPU__
    puts("PASS F7 empty and valid packets, USB errors, menu pause, reconnect and profile");
#endif
}

static void test_auto(void) {
#ifdef __PPU__
    simulate_player_one = 1;
#else
    assigned = 0;
#endif
    int prior_notice = auto_notice, prior_k1 = kb_blocked;
    intercepted = 1;
    strcpy(title, KM_TEST_ID);
    for (int pid = 40; pid < 42; ++pid) {
        tick(pid, 0); tick(pid, 0);
        assert(session.usb_mode == USB_AUTO && !session.test);
        tick(pid, KB_RAWKEY_W);
        assert(last.button[7] == 0 && session.saw_action && status_code == 4);
        tick(pid, 0);
        assert(last.button[7] == 128);
        tick(0, 0);
    }
    tick(42, 0); tick(42, 0);
    session.usb_start = sysGetSystemTime() - 12500000;
    tick(42, 0);
    assert(status_code == 5 && session.usb_packets == 0 && !session.saw_action);
    assert(auto_notice == prior_notice+3 && kb_blocked == prior_k1);
    tick(0, 0);
    strcpy(title, "BLES01976");
    int prior_reads = reads;
    tick(43, 0); tick(43, 0); tick(43, KB_RAWKEY_W);
    assert(session.usb_mode == USB_OFF && reads == prior_reads && last.button[7] == 128);
    tick(0, 0);
    intercepted = 0;
#ifdef __PPU__
    simulate_player_one = 0;
#endif
    log_event("KM USB AUTO P1 launch, relaunch, neutral, other game isolation OK");
#ifndef __PPU__
    puts("PASS USB AUTO Gamepad Test P1 launch, relaunch, neutral, other game isolation");
#endif
}

static void test_views(void) {
#ifdef __PPU__
    simulate_player_one = 1;
#else
    assigned = 0;
#endif
    strcpy(title, KM_TEST_ID);
    intercepted = 1;
    int initial = VIEW_XMB | VIEW_OSKCONF | VIEW_DIALOG;
    loaded_views = initial;
    int prior = reads;
    tick(50, 0); tick(50, 0);
    assert(session.overlay && reads == prior);
    session.views_since = sysGetSystemTime() - 1100000;
    tick(50, 0); tick(50, KB_RAWKEY_W);
    assert(!session.overlay && session.initial_views == initial);
    assert(last.button[7] == 0 && status_code == 4);
    prior = reads;
    loaded_views |= VIEW_EXPLORE;
    tick(50, KB_RAWKEY_W);
    assert(session.overlay && reads == prior && last.button[7] == 128);
    loaded_views = initial;
    tick(50, KB_RAWKEY_W);
    assert(last.button[7] == 128);
    tick(50, 0); tick(50, KB_RAWKEY_W);
    assert(last.button[7] == 0);
    intercepted = 0;
    prior = reads;
    tick(50, KB_RAWKEY_W);
    assert(session.overlay && reads == prior && last.button[7] == 128);
    intercepted = 1;
    loaded_views = 0; tick(50, 0);
    loaded_views = VIEW_XMB; tick(50, KB_RAWKEY_W);
    assert(session.overlay && last.button[7] == 128);
    tick(0, 0);
    loaded_views = VIEW_OSK;
    tick(51, 0); tick(51, 0);
    session.views_since = session.usb_start = sysGetSystemTime() - 12500000;
    tick(51, KB_RAWKEY_W);
    assert(status_code == 7 && session.overlay && !session.usb_reads);
    loaded_views = 0;
    tick(51, 0);
    assert(!session.usb_ready && !session.overlay);
    tick(51, KB_RAWKEY_W);
    assert(status_code == 4 && last.button[7] == 0);
    tick(0, 0);
    strcpy(title, "BLES01976");
    loaded_views = VIEW_XMB;
    start_usb(52);
    session.views_since = sysGetSystemTime() - 12500000;
    tick(52, KB_RAWKEY_W);
    assert(status_code == 7 && session.overlay && !session.usb_reads);
    tick(0, 0);
    intercepted = loaded_views = 0;
#ifdef __PPU__
    simulate_player_one = 0;
#endif
    log_event("KM USB resident views, menu changes, OSK, resume, title isolation OK");
#ifndef __PPU__
    puts("PASS USB resident views, menu changes, OSK, resume, title isolation");
#endif
}

#include "usb_fixture.h"

static void test_hid(void) {
    Pad pad;
    usb_init_result = USB_ERR_ALREADY_INITIALIZED;
    assert(hid_begin(0, 0) == HID_WAIT && driver && !hid_can_unload());
    assert(hid_poll(25000000, &pad) == HID_NONE && hid_reason() == 'A' && !driver);
    assert(hid_begin(0, 0) == HID_WAIT);
    config.bConfigurationValue = 0;
    assert(driver->probe(9) == USB_PROBE_FAILED && hid_reason() == 'B');
    config.bConfigurationValue = 1;
    iface.bInterfaceClass = 8; /* Never select mass storage. */
    assert(driver->probe(9) == USB_PROBE_FAILED);
    assert(hid_reason() == 'C');
    iface.bInterfaceClass = 3;
    iface.bInterfaceProtocol = 2;
    assert(driver->probe(9) == USB_PROBE_FAILED);
    assert(hid_reason() == 'D');
    iface.bInterfaceProtocol = 1;
    config.bNumInterfaces = 2;
    assert(driver->probe(9) == USB_PROBE_FAILED);
    have_second = 1;
    second = iface;
    second.bInterfaceNumber = 1;
    second.bInterfaceClass = 8;
    assert(driver->probe(9) == USB_PROBE_FAILED); /* Keyboard plus storage */
    second.bInterfaceClass = 3;
    second.bInterfaceNumber = 0;
    assert(driver->probe(9) == USB_PROBE_FAILED); /* Duplicate interface */
    second.bInterfaceNumber = 1;
    iface.bInterfaceProtocol = 2; /* Mouse first, keyboard second */
    config.bConfigurationValue = 3;
    assert(driver->probe(9) == USB_PROBE_SUCCEEDED);
    assert(hid_poll(24999999, &pad) == HID_WAIT && pad.ly == 128);
    assert(hid_poll(25000000, &pad) == HID_NONE && hid_reason() == 'E' && !driver && !usb_end_count);
    assert(hid_begin(0, 0) == HID_WAIT && driver->probe(9) == 0);
    have_second = 0;
    assert(driver->attach(9) == USB_ATTACH_FAILED);
    assert(hid_poll(25000000, &pad) == HID_NONE && hid_reason() == 'F');
    have_second = expected_index = 1;
    assert(hid_begin(0, 0x1234abcd) == HID_WAIT && targeted && driver->probe(9) == 0);
    assert(driver->attach(9) == 0);
    for (int i = 0; i < 3; i++) assert(hid_poll(i, &pad) == HID_WAIT);
    assert(hid_poll(3, &pad) == HID_READY);
    for (int side = 0; side <= 4; side += 4) {
        for (int k = 0; k < 3; ++k) {
            packet[0] = 1u << (k + side);
            int time = 10 + (side + k) * 4;
            hid_poll(time, &pad);
            assert(hid_poll(time + 1, &pad) == HID_MOVED);
            assert(pad.down[L3] == (k == 0) && pad.down[CROSS] == (k == 1) &&
                   pad.down[DP_DOWN] == (k == 2));
            packet[0] = 0;
            hid_poll(time + 2, &pad); hid_poll(time + 3, &pad);
            assert(!pad.down[L3] && !pad.down[CROSS] && !pad.down[DP_DOWN]);
        }
    }
    packet[2] = KB_RAWKEY_W;
    hid_poll(40, &pad);
    delay_done = 1;
    hid_poll(41, &pad);
    assert(pad.ly == 0);
    hid_poll(10000, &pad);
    assert(pad.ly == 0);
    hid_poll(50000, &pad);
    assert(pad.ly == 128);
    delayed(0, 8, NULL);
    delay_done = 0;
    memset(packet, 0, sizeof(packet));
    driver->detach(9);
    assert(hid_poll(51000, &pad) == HID_LEFT && !targeted && pad.ly == 128);
    config.bNumInterfaces = config.bConfigurationValue = iface.bInterfaceProtocol = 1;
    have_second = expected_index = 0;
    usb_init_result = 0;
    driver_error = USB_ERR_FATAL;
    assert(hid_begin(0, 0) == HID_ERROR && hid_error() == USB_ERR_FATAL && usb_end_count == 1);
    driver_error = 0;
    assert(hid_begin(0, 0) == HID_WAIT && driver->attach(9) == 0);
    control_error = USB_ERR_INVALID_PARAM;
    assert(hid_poll(1, &pad) == HID_ERROR && !driver);
    control_error = 0;
    assert(hid_begin(0, 0) == HID_WAIT && driver->attach(9) == 0);
    delay_done = 1;
    assert(hid_poll(1, &pad) == HID_WAIT);
    assert(hid_poll(800000, &pad) == HID_ERROR && !driver && !hid_can_unload());
    delayed(0, 0, NULL);
    delay_done = 0;
    hid_end();
    assert(hid_can_unload());
    assert(hid_begin(0, 0) == HID_WAIT && driver->attach(9) == 0);
    report_size = 3;
    for (int i = 0; i < 3; i++) assert(hid_poll(i, &pad) == HID_WAIT);
    assert(hid_poll(7, &pad) == HID_BAD && pad.ly == 128 && !driver);
    report_size = 8;
    assert(hid_begin(0, 0) == HID_WAIT && driver->attach(9) == 0);
    assert(hid_poll(45000000, &pad) == HID_TIMEOUT && !driver);
    assert(hid_begin(0, 0) == HID_WAIT && driver->attach(9) == 0);
    driver->detach(9);
    assert(hid_poll(5, &pad) == HID_LEFT && !driver);

#ifdef __PPU__
    simulate_player_one = 1;
#else
    assigned = 0;
#endif
    uint8_t mode = KM_HID_ARMED;
    strcpy(title, "BLES01976");
    assert(km_write(KM_TEST_FILE, &mode, 1));
    tick(61, 0); tick(61, 0);
    assert(!session.hid_test && !driver);
    tick(0, 0);
    strcpy(title, KM_TEST_ID);
    assert(km_write(KM_TEST_FILE, &mode, 1));
    intercepted = 1;
    loaded_views = VIEW_DIALOG;
    int old_reads = reads;
    tick(62, 0); tick(62, 0);
    assert(session.hid_test && !driver);
    session.hid_start = sysGetSystemTime() - 2000000;
    tick(62, 0);
    assert(session.hid_state == HID_WAIT && driver && !targeted && driver->attach(9) == 0);
    assert(driver->attach(10) == USB_ATTACH_FAILED);
    for (int i = 0; i < 4; ++i) tick(62, 0);
    assert(session.hid_state == HID_READY && last.button[7] == 128);
    packet[2] = KB_RAWKEY_W; packet[3] = KB_RAWKEY_D;
    tick(62, 0); tick(62, 0);
    assert(session.hid_state == HID_MOVED && last.button[7] == 0 && last.button[6] == 255);
    packet[0] = 0x52; /* L Shift, R Ctrl and R Alt */
    tick(62, 0); tick(62, 0);
    assert(last.button[2] == (PAD_CTRL_L3 | PAD_CTRL_DOWN) && last.button[3] == PAD_CTRL_CROSS);
    packet[4] = 1; /* HID rollover */
    tick(62, 0); tick(62, 0);
    assert(last.button[7] == 128 && last.button[6] == 128 && !last.button[2] && !last.button[3]);
    memset(packet, 0, sizeof(packet));
    packet[2] = KB_RAWKEY_S;
    tick(62, 0); tick(62, 0);
    assert(last.button[7] == 255);
    menu = 1; tick(62, 0);
    assert(!driver && session.hid_state == HID_MENU && last.button[7] == 128);
    assert(reads == old_reads);
    tick(0, 0);
    intercepted = menu = loaded_views = 0;
    tick(63, 0); tick(63, 0);
    assert(!session.hid_test && !driver && session.usb_mode == USB_AUTO);
    tick(0, 0);
    uint8_t request[5] = {KM_HID_ARMED, 0x12, 0x34, 0xab, 0xcd};
    assert(km_write(KM_TEST_FILE, request, 5));
    tick(64, 0); tick(64, 0);
    assert(session.hid_test && session.hid_usb_id == 0x1234abcd && !driver);
    session.hid_start = sysGetSystemTime() - 2000000;
    tick(64, 0);
    assert(driver && targeted);
    tick(0, 0);
    assert(!driver && !targeted && km_read(KM_TEST_FILE, &mode, 1) == 1 && !mode);
    request[1] = request[2] = 0;
    assert(km_write(KM_TEST_FILE, request, 5));
    tick(65, 0); tick(65, 0);
    assert(!session.hid_test && !driver && !session.hid_usb_id);
    tick(0, 0);
#ifdef __PPU__
    simulate_player_one = 0;
#endif
    log_event("KM HID F8 simulated USB to LDD, P1, menu, unplug and one-shot OK");
#ifndef __PPU__
    puts("PASS HID boot driver, descriptors, callbacks, errors, WASD, menu, detach and one-shot");
#endif
}

static void test_portable(void) {
    int prior = reads;
    Session s;
    portable_begin(&s);
    assert(portable_step(&s, 0) > 0 && !s.active && !driver);
    s.start_us = sysGetSystemTime() - 120000001;
    assert(!portable_step(&s, 0) && !driver && s.disabled);
    strcpy(title, "BLES01976");
    portable_begin(&s);
    assert(!portable_step(&s, 70) && !s.active && !driver);
    strcpy(title, KM_TEST_ID);
    assert(!portable_step(&s, 71) && !s.active);
    portable_begin(&s);
    assert(portable_step(&s, 72));
    assert(!portable_step(&s, 73) && !s.active);
#ifndef __PPU__
    assigned = 1;
    portable_begin(&s);
    assert(portable_step(&s, 74));
    assert(!portable_step(&s, 74) && !driver && !registered);
    assigned = 0;
#else
    simulate_player_one = 1;
#endif
    portable_begin(&s);
    assert(portable_step(&s, 75) && !s.active);
    assert(portable_step(&s, 75) && s.active && !driver);
    s.hid_start = sysGetSystemTime() - 2000000;
    loaded_views = VIEW_DIALOG;
    assert(portable_step(&s, 75) && driver && s.hid_state == HID_WAIT);
    assert(driver->attach(9) == 0);
    memset(packet, 0, sizeof(packet));
    for (int n = 0; n < 4; ++n) assert(portable_step(&s, 75));
    assert(s.hid_state == HID_READY);
    packet[2] = KB_RAWKEY_W;
    for (int n = 0; n < 2; ++n) assert(portable_step(&s, 75));
    assert(s.hid_state == HID_MOVED);
#ifdef __PPU__
    int port = __real_ioPadLddGetPortNo(s.output.handle);
    padData out = {0};
    assert(port >= 0 && !ioPadGetData(port, &out) && out.len >= 8 && out.button[7] == 0);
#else
    assert(last.button[7] == 0);
#endif
    packet[2] = 0;
    for (int n = 0; n < 2; ++n) assert(portable_step(&s, 75));
#ifdef __PPU__
    assert(!ioPadGetData(port, &out) && out.len >= 8 && out.button[7] == 128);
#else
    assert(last.button[7] == 128);
#endif
    loaded_views = VIEW_OSK;
    assert(!portable_step(&s, 75) && !driver && !s.active && s.disabled);
    loaded_views = 0;
    assert(!portable_step(&s, 76) && !driver);
    portable_stop(&s);
    portable_begin(&s);
    assert(portable_step(&s, 77) && portable_step(&s, 77));
    s.hid_start = sysGetSystemTime() - 2000000;
    assert(portable_step(&s, 77) && driver);
    assert(!portable_step(&s, 0) && !driver && s.disabled && hid_can_unload());
    assert(reads == prior);
#ifdef __PPU__
    simulate_player_one = 0;
#else
    assert(!registered && registrations == unregistrations);
    puts("PASS portable P1 HID, idle expiry, wrong title, P2, WASD, menu, cleanup and one-shot");
#endif
    log_event("KM portable HID P1 readback, W and release, idle, title, menu, cleanup OK");
}

static void test_live(void) {
    session_stop(&session);
    uint64_t ping = (uint64_t)sysGetSystemTime() + 1;
    uint8_t request = KM_LIVE_ARMED;
    mods = buttons = dx = disconnected = intercepted = read_error = empty_packet = 0;
    menu = loaded_views = port_failures = mouse_blocked = 0;
    present = 1;
#ifndef __PPU__
    assigned = 0;
    insert_error = reject_neutral = unregister_error = 0;
    int opens = registrations;
#endif
    assert(save_profile(&defaults, "", 0));
    strcpy(title, "KMUSB0001");
    assert(km_write(KM_TEST_FILE, &request, 1));
    uint64_t stale = ping + 60000000;
    assert(km_write(KM_PING_FILE, &stale, sizeof(stale)));
    reply_to_launcher(&session); assert(!session.usb_mode);
    assert(km_write(KM_PING_FILE, &ping, sizeof(ping)));
    tick(0, 0); tick(120, 0); tick(120, 0);
    assert(session.usb_mode == USB_LIVE && !session.active);
    loaded_views = VIEW_XMB | VIEW_EXPLORE;
    tick(0, 0);
    assert(session.output.ready && !session.title[0] && !session.dedicated && x1 == 1);
    int handle = session.output.handle;
    intercepted = empty_packet = 1;
    session.usb_start = sysGetSystemTime() - 13000000;
    status_code = -1;
    tick(0, KB_RAWKEY_W);
    assert(session.xmb_checked && status_code == 5 && !last.button[2]);
    intercepted = empty_packet = 0;
    tick(0, KB_RAWKEY_W);
    assert(last.button[2] == PAD_CTRL_UP && last.button[7] == 128 && x2 == 1);
#ifndef __PPU__
    empty_packet = 1;
    tick(0, 0); assert(last.button[2] == PAD_CTRL_UP);
    clock_us += 350000;
    tick(0, 0); assert(!last.button[2]);
    unsigned changes = session.input.mod_changes;
    mods = 2; tick(0, 0);
    mods = 0; tick(0, 0);
    assert(session.input.mod_changes == changes + 2);
    empty_packet = 0;
#endif
    tick(0, KB_RAWKEY_D);
    assert(last.button[2] == PAD_CTRL_RIGHT && last.button[6] == 128);
    tick(0, KB_RAWKEY_HOME);
    assert(last.button[0] == 1);
    intercepted = mouse_blocked = 1;
    loaded_views |= VIEW_DIALOG;
    tick(0, KB_RAWKEY_S);
    assert(!last.button[0] && last.button[2] == PAD_CTRL_DOWN && !session.overlay);
    empty_packet = 1;
    tick(0, KB_RAWKEY_S);
    assert(!last.button[2] && last.button[7] == 128);
    empty_packet = 0;
    tick(0, KB_RAWKEY_A); assert(last.button[2] == PAD_CTRL_LEFT);
    present = 0; tick(0, 0); assert(!last.button[2]);
    present = 1; tick(0, 0); tick(0, KB_RAWKEY_W); assert(last.button[2] == PAD_CTRL_UP);
    session_wait(&session);
    assert(session.release && session.active && session.output.handle == handle);
    strcpy(title, KM_TEST_ID);
    tick(121, 0); tick(121, 0);
#ifndef __PPU__
    old_mode = KB_RMODE_INPUTCHAR;
    old_type = KB_CODETYPE_ASCII;
    clock_us += 3100000;
    tick(121, 0);
    assert(session.mode_checked && old_mode == KB_RMODE_PACKET && old_type == KB_CODETYPE_RAW);
#endif
    status_code = -1;
    tick(121, KB_RAWKEY_W);
    assert(session.usb_mode == USB_LIVE && last.button[7] == 0 && !last.button[2] && status_code == 4);
    intercepted = 0; tick(121, KB_RAWKEY_W); assert(last.button[7] == 0);
    intercepted = 1; tick(121, KB_RAWKEY_S); assert(last.button[7] == 255);
    int prior = reads;
    menu = 1; tick(121, KB_RAWKEY_W);
    assert(session.overlay && last.button[7] == 128 && reads == prior && old_mode == KB_RMODE_INPUTCHAR);
    menu = 0; tick(121, 0); tick(121, KB_RAWKEY_W);
    assert(last.button[7] == 0);
    dx = 3; tick(121, 0); dx = 0; assert(last.button[4] == 152);
    strcpy(title, "BLES01807");
    tick(122, KB_RAWKEY_W); assert(last.button[7] == 128);
    tick(122, 0); tick(122, KB_RAWKEY_B);
    assert(session.dedicated && last.button[3] == PAD_CTRL_CROSS);
    tick(0, 0); tick(0, KB_RAWKEY_B);
    assert(x1 == 2 && !last.button[3] && !session.dedicated && session.output.handle == handle);
    tick(0, KB_RAWKEY_W); assert(last.button[2] == PAD_CTRL_UP);
    TitleList recent;
    assert(title_list(&recent) >= 2 && !strcmp(recent.ids[0], title));
    log_event("KM live XMB D-pad, PS views, focus, GMPADTEST analog, profile switch, return OK");
#ifndef __PPU__
    assert(opens + 1 == registrations && registered);
    insert_error = 1; tick(0, KB_RAWKEY_SPACE);
    assert(session.retry_ticks && !registered);
    insert_error = 0;
    for (int i = 0; i < 51; ++i) tick(0, 0);
    assert(registered && registrations == opens + 2);
    tick(0, KB_RAWKEY_S); assert(last.button[2] == PAD_CTRL_DOWN);
#endif
    session_park(&session);
    assert(!session.active && session.usb_mode == USB_LIVE);
    tick(0, 0); assert(session.output.ready);
    strcpy(title, "KMUSB0001");
    tick(123, 0);
    assert(!session.active && old_mode == KB_RMODE_INPUTCHAR && old_type == KB_CODETYPE_ASCII);
    request = 0;
    assert(km_write(KM_TEST_FILE, &request, 1));
    tick(123, 0); assert(session.usb_mode == USB_LIVE); /* Old ping is ignored. */
    ++ping;
    assert(km_write(KM_PING_FILE, &ping, sizeof(ping)));
    tick(123, 0); tick(0, 0);
    assert(!session.active && session.usb_mode == USB_OFF);
#ifndef __PPU__
    assert(!registered && registrations == unregistrations);
    puts("PASS live XMB, PS menu, OSK, hotplug, game profiles, one LDD handle, recovery and F5");
#endif
}

int main(void) {
    log_event("KM session test started");
    strcpy(title, "KMUSB0001");
    uint64_t ping = 1234;
    PluginReply reply;
    LastResult last_status;
    assert(km_write(KM_PING_FILE, &ping, sizeof(ping)));
    tick(0, 0); tick(1, 0); tick(1, 0);
    assert(!reads && !session.active && !session.disabled);
    assert(km_read(KM_PONG_FILE, &reply, sizeof(reply)) == 1 && reply.request == ping &&
           reply.major == KM_MAJOR && reply.minor == KM_MINOR);
    remember_notice("KM | H4-A | test");
    tick(1, 0);
    assert(km_read(KM_LAST_FILE, last_status, sizeof(last_status)) == 1 && strstr(last_status, "H4-A"));
    ++ping;
    assert(km_write(KM_PING_FILE, &ping, sizeof(ping)));
    tick(1, 0);
    assert(km_read(KM_PONG_FILE, &reply, sizeof(reply)) == 1 && reply.request == ping);
    log_event("KM VSH launch, repeat, last result OK");
    assert(!title_valid("../profile") && !title_valid("ABCD1234"));
    assert(!save_profile(&defaults, "../game", 0));
    Profile custom = defaults;
    custom.key[CROSS] = KB_RAWKEY_B;
    assert(save_profile(&custom, "BLES01807", 0));
    assert(save_profile(&driving_defaults, "BLES01807", 1));
    strcpy(title, "BLES01807");
    tick(2, 0); tick(2, 0);
    assert(session.active && session.output.ready);
    tick(2, KB_RAWKEY_HOME);
    assert(last.button[0] == 1 && !last.button[2] && !last.button[3]);
    tick(2, 0); assert(!last.button[0]);
    log_event("KM PS report and release OK");
    tick(2, KB_RAWKEY_B);
    assert(last.button[3] == PAD_CTRL_CROSS);
    tick(2, KB_RAWKEY_W);
    assert(last.button[7] == 0 && !last.button[3]);
    tick(2, KB_RAWKEY_F11); tick(2, KB_RAWKEY_F11); tick(2, KB_RAWKEY_W);
    assert(session.driving && last.button[3] == PAD_CTRL_R2 && last.button[7] == 128);
    mods = 5;
    tick(2, KB_RAWKEY_F10); mods = 0; tick(2, KB_RAWKEY_W);
    assert(session.paused && !last.button[3]);
    mods = 5; tick(2, KB_RAWKEY_F10); mods = 0;
    tick(2, KB_RAWKEY_S); assert(last.button[3] == PAD_CTRL_L2);
    intercepted = 1;
    tick(2, KB_RAWKEY_S);
    assert(!last.button[3] && old_mode == KB_RMODE_INPUTCHAR && old_type == KB_CODETYPE_ASCII);
    intercepted = 0; tick(2, 0); tick(2, KB_RAWKEY_W);
    assert(last.button[3] == PAD_CTRL_R2);
    present = 0; tick(2, 0); assert(!last.button[3]);
    present = 1; tick(2, 0);
    log_event("KM session A custom, drive, pause, release OK");
    strcpy(title, "ABCD12345");
    tick(3, 0); tick(3, 0); tick(3, KB_RAWKEY_B);
    assert(!session.driving && !last.button[3]);
    mods = 2; tick(3, 0); mods = 0;
    assert(last.button[3] == PAD_CTRL_CROSS);
    buttons = 1; dx = 3; tick(3, 0);
    assert(last.button[3] == PAD_CTRL_R2 && last.button[4] == 152);
    disconnected = 1; tick(3, 0);
    assert(!last.button[3] && last.button[4] == 128);
    int prior = reads;
    tick(0, 0); tick(0, 0);
    assert(reads == prior && !session.active && old_mode == KB_RMODE_INPUTCHAR);
    TitleList recent;
    assert(title_list(&recent) == 2 && !strcmp(recent.ids[0], title));
    log_event("KM session B fallback, mouse, idle OK");
    port_tests();
#ifndef __PPU__
    strcpy(title, "GMPADTEST");
    tick(11, 0); tick(11, 0);
    assert(p2_hint == 1);
    tick(11, KB_RAWKEY_HOME);
    assert(last.button[0] == 1 && !last.button[2] && !last.button[3]);
    intercepted = 1;
    int prior_reads = reads;
    for (int n = 0; n < 502; ++n) tick(11, KB_RAWKEY_HOME);
    assert(!last.button[0] && kb_blocked == 1 && reads == prior_reads);
    assigned = 0;
    for (int n = 0; n < 100; ++n) tick(11, 0);
    assert(p1_notice == 1 && session.output.port == 0 && session.usb_mode == USB_AUTO);
    assert(auto_notice == 1);
    intercepted = 0; tick(11, KB_RAWKEY_HOME);
    assert(!last.button[0] && !kb_restored);
    tick(11, 0); tick(11, KB_RAWKEY_HOME);
    assert(last.button[0] == 1);
    assigned = 1;
    for (int n = 0; n < 100; ++n) tick(11, 0);
    assert(session.usb_mode == USB_OFF);
    intercepted = 1;
    for (int n = 0; n < 502; ++n) tick(11, 0);
    intercepted = 0; tick(11, KB_RAWKEY_HOME);
    assert(!last.button[0] && kb_restored == 1);
    tick(0, 0); assert(!last.button[0]);
    assigned = 0;
    puts("PASS Home/PS, P2 to P1 to P2, system focus wait and release");
    insert_error = 1; tick(4, 0); tick(4, 0); tick(4, KB_RAWKEY_SPACE);
    assert(session.disabled && !registered);
    tick(0, 0);
    for (int n = 0; n < 260; ++n) {
        custom.gain = n%20+1;
        assert(save_profile(&custom, "BLES01807", 1));
    }
    Profile read;
    assert(load_profile(&read, "BLES01807", 1) == 1 && read.gain == 20);
    assert(load_profile(&read, "BLES01807", 0) == 1 && read.gain == 8);
    puts("PASS VSH session transitions, profiles, restore, unplug, LDD errors and generation wrap");
#endif
#ifndef __PPU__
    insert_error = 0;
#endif
    test_analog();
    test_usb();
    test_auto();
    test_views();
    test_hid();
    test_portable();
    test_live();
    log_event("KM session test done");
    return 0;
}
#endif
