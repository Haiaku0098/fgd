/* Simulate the hardware calls only. Compile the actual application and PSL1GHT
 * input/video structs on the host. No access to physical USB devices or files. */
#include <assert.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <io/kb.h>
#include <io/mouse.h>
#include <sysutil/sysutil.h>
#include <sysutil/video.h>
#include <sysutil/msg.h>
#include "font8x8.h"

static sysutilCallback callback;
static gcmContextData context;
static unsigned flips, waits, attempts;
static uint32_t *pixels[2];
static unsigned width, height;

static int scenario(const char *s) { return strcmp(getenv("CASE"), s) == 0; }

FILE *__real_fopen(const char *path, const char *mode);
FILE *__wrap_fopen(const char *path, const char *mode) {
    if (scenario("no-log") || strcmp(path, "/dev_hdd0/tmp/km_phase1.log")) return NULL;
    return __real_fopen("events.log", mode);
}

int __wrap_usleep(useconds_t usec) {
    assert(++waits <= 2100);
    return 0;
}

void __real_gfx_draw_string(VideoContext *, int, int, const char *, uint32_t, int);
void __wrap_gfx_draw_string(VideoContext *v, int x, int y, const char *s, uint32_t c, int scale) {
    assert(x >= 0 && x + 8*scale*strlen(s) <= v->width);
    assert(y >= 0 && y + 8*scale <= (int)v->height);
    if (flips < 4) printf("%u %s\n", flips, s);
    __real_gfx_draw_string(v, x, y, s, c, scale);
}

s32 sysUtilRegisterCallback(s32 slot, sysutilCallback cb, void *data) {
    if (scenario("callback")) return -10;
    callback = cb;
    return 0;
}
s32 sysUtilUnregisterCallback(s32 slot) { callback = NULL; return 0; }
s32 sysUtilCheckCallback(void) {
    if (callback && (flips >= (scenario("long") ? 125u : 5u) ||
        (scenario("quit-busy") && waits > 30)))
        callback(SYSUTIL_EXIT_GAME, 0, NULL);
    return 0;
}
s32 msgDialogOpen2(msgType type, const char *msg, msgDialogCallback cb, void *data, void *unused) {
    if (!scenario("dialog-timeout")) cb(MSG_DIALOG_BTN_OK, data);
    return 0;
}
s32 msgDialogAbort(void) { puts("Dialog timed out"); return 0; }
s32 ioKbInit(u32 max) { assert(flips && max == 7); return scenario("kb-error") ? -31 : 0; }
s32 ioKbEnd(void) { assert(!scenario("kb-error")); return 0; }
s32 ioKbGetInfo(KbInfo *i) {
    i->status[0] = !(scenario("empty") || (scenario("unplug") && flips == 2));
    if (scenario("two")) i->status[1] = 1;
    return 0;
}
s32 ioKbSetCodeType(u32 p, KbCodeType type) {
    assert(type == KB_CODETYPE_RAW);
    return scenario("mode-error") ? -1 : 0;
}
s32 ioKbSetReadMode(u32 p, KbRmode m) { assert(m == KB_RMODE_PACKET); return 0; }
s32 ioKbRead(u32 p, KbData *k) {
    assert(p == 0 && !scenario("mode-error"));
    k->mkey._KbMkeyU.mkeys = 3;
    k->nb_keycode = 1;
    k->keycode[0] = 4;
    if (scenario("negative")) k->nb_keycode = -1;
    if (scenario("reverse") && flips == 2) { k->keycode[1] = KB_RAWKEY_ESCAPE; k->nb_keycode = 2; }
    if (scenario("bad-count")) k->nb_keycode = MAX_KEYCODES + 1;
    if (scenario("held") && flips != 2) k->keycode[0] = KB_RAWKEY_ESCAPE;
    if (flips == 2 && (scenario("esc") || scenario("combo"))) {
        k->keycode[0] = KB_RAWKEY_ESCAPE;
        if (scenario("combo")) { k->keycode[1] = 4; k->nb_keycode = 2; }
    }
    return 0;
}
s32 ioMouseInit(u32 max) { assert(flips && max == 7); return scenario("mouse-error") ? -32 : 0; }
s32 ioMouseEnd(void) { assert(!scenario("mouse-error")); return 0; }
s32 ioMouseGetInfo(mouseInfo *m) {
    m->status[0] = !(scenario("empty") || (scenario("unplug") && flips == 2));
    if (scenario("two")) m->status[1] = 1;
    return 0;
}
s32 ioMouseGetData(u32 p, mouseData *m) {
    assert(p == 0);
    m->update = 1; m->buttons = 1; m->x_axis = 5; m->y_axis = -2; m->wheel = 1;
    return 0;
}

s32 videoGetState(s32 out, s32 i, videoState *state) {
    if (scenario("state")) return -13;
    state->state = (scenario("busy") || (scenario("retry") && waits < 4))
                 ? VIDEO_STATE_BUSY : VIDEO_STATE_ENABLED;
    state->displayMode.resolution = scenario("sd") ? VIDEO_RESOLUTION_480 :
        scenario("pal") ? VIDEO_RESOLUTION_576 :
        scenario("fullhd") ? VIDEO_RESOLUTION_1080 : VIDEO_RESOLUTION_720;
    return 0;
}
s32 videoGetResolution(s32 id, videoResolution *res) {
    if (scenario("resolution")) return -14;
    res->width  = id == VIDEO_RESOLUTION_720 ? 1280 : id == VIDEO_RESOLUTION_1080 ? 1920 : 720;
    res->height = id == VIDEO_RESOLUTION_720 ? 720 : id == VIDEO_RESOLUTION_1080 ? 1080 :
                  id == VIDEO_RESOLUTION_576 ? 576 : 480;
    width = res->width; height = res->height;
    return 0;
}
s32 videoGetResolutionAvailability(u32 out, u32 id, u32 aspect, u32 opt) {
    return id == VIDEO_RESOLUTION_480 ? 1 : 0;
}
s32 videoConfigure(s32 out, videoConfiguration *cfg, void *opt, s32 blocking) {
    assert(cfg->pitch == width * 4);
    ++attempts;
    if (scenario("reject") || (scenario("fallback") && attempts == 1)) return -15;
    return 0;
}
s32 rsxInit(gcmContextData **c, u32 cmd, u32 size, const void *host) {
    assert(size > cmd && (uintptr_t)host % 1048576 == 0);
    *c = scenario("null-context") ? NULL : &context;
    return scenario("rsx") ? -16 : 0;
}
void *rsxMemalign(u32 alignment, u32 size) {
    static unsigned count;
    assert(count < 2 && size == width * height * 4);
    if (scenario("memory") && count == 1) return NULL;
    return pixels[count++] = memalign(alignment, size);
}
s32 rsxAddressToOffset(const void *ptr, u32 *o) { *o = 0; return scenario("offset") ? -17 : 0; }
void rsxFlushBuffer(gcmContextData *c) {}
s32 gcmSetDisplayBuffer(u8 i, u32 o, u32 pitch, u32 w, u32 h) {
    return scenario("buffer") || scenario("dialog-timeout") ? -18 : 0;
}
void gcmSetFlipMode(u32 mode) {}
void gcmSetWaitFlip(gcmContextData *c) {}
void gcmResetFlipStatus(void) {}
u32 gcmGetFlipStatus(void) { return scenario("stuck") || scenario("quit-busy"); }
s32 gcmSetFlip(gcmContextData *c, u8 i) {
    assert(i == flips % 2 && pixels[i]);
    if (scenario("flip") || (scenario("late-flip") && flips == 2)) return -19;
    if (getenv("FRAME") && flips == 1) {
        FILE *f = __real_fopen(getenv("FRAME"), "wb");
        assert(f);
        fprintf(f, "P6\n%u %u\n255\n", width, height);
        for (unsigned j = 0; j < width * height; ++j) {
            uint32_t c = pixels[i][j];
            fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f);
        }
        fclose(f);
    }
    printf("flip %u\n", ++flips);
    return 0;
}
