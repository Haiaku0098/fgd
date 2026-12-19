/* Exercise the same session and profile code that the resident module runs.
   The simulated XMB, keyboard and mouse exist only in this test process. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <io/pad.h>
#include <io/mouse.h>
#include "session.h"
#include "diagnostics.h"
#ifdef __PPU__
#include <sys/process.h>
SYS_PROCESS_PARAM(1001, 0x100000);
int check_running(void) { return 1; }
#endif

static Session session;
static TitleId title;
static int intercepted, present = 1, reads, disconnected;
#ifndef __PPU__
static int insert_error;
#endif
static int old_mode = KB_RMODE_INPUTCHAR, old_type = KB_CODETYPE_ASCII;
static int key, mods, dx, buttons;
static padData last;
static struct { char path[96]; unsigned size; unsigned char bytes[96]; } disk[24];

int km_read(const char *path, void *buf, unsigned size) {
    for (int i = 0; i < 24; ++i) if (!strcmp(disk[i].path, path)) {
        if (size != disk[i].size) return -1;
        memcpy(buf, disk[i].bytes, size);
        return 1;
    }
    return 0;
}

int km_write(const char *path, const void *buf, unsigned size) {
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
void game_notice(const char *msg) { (void)msg; }
#ifndef __PPU__
void log_event(const char *format, ...) { (void)format; }
static int registered;
s32 ioPadGetInfo2(padInfo2 *p) { p->max = 7; return 0; }
s32 ioPadInit(u32 n) { assert(0); return -1; }
s32 ioPadEnd(void) { assert(0); return -1; }
s32 ioPadLddRegisterController(void) { assert(!registered); registered = 1; return 11; }
s32 ioPadLddGetPortNo(s32 h) { assert(h == 11 && registered); return 1; }
s32 ioPadLddUnregisterController(s32 h) {
    assert(registered && h == 11);
    assert(!last.button[2] && !last.button[3]);
    for (int i = 4; i < 8; ++i) assert(last.button[i] == 128);
    registered = 0;
    return 0;
}
u32 ioPadLddDataInsert(s32 h, padData *d) {
    assert(h == 11 && registered);
    if (insert_error && d->button[3]) return 1;
    last = *d;
    return 0;
}
#endif

/* The PPU test wraps just the input hardware. The output uses RPCS3 sys_io. */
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
    assert(present && old_mode == KB_RMODE_PACKET && old_type == KB_CODETYPE_RAW);
    d->keycode[0] = key;
    d->nb_keycode = 1;
    d->mkey._KbMkeyU.mkeys = mods;
    return 0;
}
s32 MOCK(ioMouseGetInfo)(mouseInfo *i) { i->status[0] = !disconnected; return 0; }
s32 MOCK(ioMouseInit)(u32 n) { assert(0); return -1; }
s32 MOCK(ioMouseEnd)(void) { assert(0); return -1; }
s32 MOCK(ioMouseGetData)(u32 p, mouseData *d) {
    d->update = 1; d->buttons = buttons; d->x_axis = dx; return 0;
}

static void tick(int pid, int k) {
    key = k;
    session_step(&session, pid);
#ifdef __PPU__
    if (session.active && session.output.port >= 0) {
        padData d = {0};
        if (ioPadGetData(session.output.port, &d) == 0 && d.len >= 8) last = d;
    }
#endif
}

int main(void) {
    log_event("KM session test started");
    strcpy(title, "KMUSB0001");
    tick(0, 0); tick(1, 0); tick(1, 0);
    assert(!reads && !session.active);
    assert(!title_valid("../profile") && !title_valid("ABCD1234"));
    assert(!save_profile(&defaults, "../game", 0));
    Profile custom = defaults;
    custom.key[CROSS] = KB_RAWKEY_B;
    assert(save_profile(&custom, "BLES01807", 0));
    assert(save_profile(&driving_defaults, "BLES01807", 1));
    strcpy(title, "BLES01807");
    tick(2, 0); tick(2, 0);
    assert(session.active && session.output.port >= 0);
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
#ifndef __PPU__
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
    log_event("KM session test done");
    return 0;
}
