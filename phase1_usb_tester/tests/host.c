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
#include "paint.h"
#include <stdarg.h>
#include "app.h"
#include "diagnostics.h"
#include <io/pad.h>

static sysutilCallback callback;
static gcmContextData context;
static unsigned flips, waits, attempts;
static uint32_t *pixels[2];
static unsigned width, height;
s64 sysGetSystemTime(void) { return 100000LL * flips; }

static int scenario(const char *s) { return strcmp(getenv("CASE"), s) == 0; }

static int scripted(void) { return getenv("KEYS") != NULL; }

FILE *__real_fopen(const char *path, const char *mode);
FILE *__wrap_fopen(const char *path, const char *mode) {
    const char *prefix = KM_DIR "km_";
    if (!strncmp(path, prefix, strlen(prefix)) && strstr(path, ".bin")) {
        const char *leaf = path+strlen(KM_DIR);
        assert(!strchr(leaf, '/') && strstr(leaf, ".bin"));
        if ((scenario("no-save") || scenario("wm-storage")) && mode[0]=='w') return NULL;
        if (scenario("wm-verify") && mode[0]=='r' && !strcmp(path, KM_TEST_FILE)) return NULL;
        return __real_fopen(leaf, mode);
    }
    if (scenario("no-log") || strcmp(path, "/dev_hdd0/tmp/km_phase1.log")) return NULL;
    return __real_fopen("events.log", mode);
}

int __wrap_usleep(useconds_t usec) {
    assert(++waits <= 2100);
    return 0;
}

void __real_label(int, int, int, uint32_t, const char *, ...);
void __wrap_label(int x, int y, int size, uint32_t c, const char *fmt, ...) {
    char s[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(s, sizeof(s), fmt, args);
    va_end(args);
    assert(x >= 0 && x + text_width(s,size) <= 1280);
    assert(y >= 0 && y + size <= 720);
    if (flips < 4 || scripted()) printf("%u %s\n", flips, s);
    __real_label(x, y, size, c, "%s", s);
}

s32 sysUtilRegisterCallback(s32 slot, sysutilCallback cb, void *data) {
    if (scenario("callback")) return -10;
    callback = cb;
    return 0;
}
s32 sysUtilUnregisterCallback(s32 slot) { callback = NULL; return 0; }
s32 sysUtilCheckCallback(void) {
    unsigned limit = scripted() ? 1 + strlen(getenv("KEYS"))/2 : (scenario("long") ? 125u : 5u);
    if (flips == 4 && (scenario("overlay") || scenario("ps-overlay"))) callback(SYSUTIL_MENU_OPEN, 0, NULL);
    if (flips == 5 && (scenario("overlay") || scenario("ps-overlay"))) callback(SYSUTIL_MENU_CLOSE, 0, NULL);
    if (callback && (flips >= limit ||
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
static int char_mode;
s32 ioKbSetReadMode(u32 p, KbRmode m) {
    assert(m == KB_RMODE_PACKET || m == KB_RMODE_INPUTCHAR);
    if (scenario("packet-only") && m == KB_RMODE_INPUTCHAR) return -1;
    if (scenario("restore-packet") && char_mode && m == KB_RMODE_PACKET) {
        char_mode = 0;
        return -1;
    }
    char_mode = m == KB_RMODE_INPUTCHAR;
    if (scripted()) printf("mode %u %s\n", flips, char_mode ? "event" : "packet");
    return 0;
}
s32 ioKbRead(u32 p, KbData *k) {
    assert(p == 0 && !scenario("mode-error"));
    if (scripted()) {
        unsigned code;
        assert(sscanf(getenv("KEYS")+(flips-1)*2, "%2x", &code) == 1);
        k->nb_keycode = code == 0xff ? 0 : 1;
        if (code >= KEY_CTRL && code <= KEY_RGUI) {
            if (scenario("raw-mod")) k->keycode[0] = code;
            else if (scenario("flag-mod")) k->keycode[0] = KB_RAWDAT | code;
            else {
                k->mkey._KbMkeyU.mkeys = 1u << (code - KEY_CTRL);
                if (scenario("only-mod")) k->nb_keycode = 0;
            }
        } else k->keycode[0] = code;
        if (code == 0xf8) {
            k->mkey._KbMkeyU.mkeys = 32;
            k->keycode[0] = KB_RAWKEY_SPACE;
        }
        if (code == 0xf7 || code == 0xf6) {
            /* Simulated device with no PACKET press until its peer is
               released. A character event reports the lone held key. */
            k->keycode[0] = 0;
            k->nb_keycode = 0;
            k->mkey._KbMkeyU.mkeys = (code == 0xf6 || char_mode) ? 2 : 0;
        }
        if (code == 0xf9 || code == 0xfa) {
            k->mkey._KbMkeyU.mkeys = 1;
            k->keycode[0] = code == 0xf9 ? KB_RAWKEY_ENTER : KEY_RSHIFT;
        }
        if (code == 0xfc || code == 0xfd) {
            k->mkey._KbMkeyU.mkeys = 2;
            k->nb_keycode = 3;
            k->keycode[0] = KB_RAWKEY_W;
            k->keycode[1] = code == 0xfc ? KB_RAWKEY_S : KB_RAWKEY_D;
            k->keycode[2] = KB_RAWKEY_L;
        }
        if (code == 0xfe) {
            k->mkey._KbMkeyU.mkeys = 5;
            k->keycode[0] = KB_RAWKEY_F1;
        }
        if (scenario("read-error") && flips == 2) return -32;
        return 0;
    }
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
    if (scripted() && !scenario("click") && !scenario("usb") && !scenario("mouse-hold") && !scenario("mouse-map") && !scenario("mouse-limit"))
        m->status[0] = 0;
    return 0;
}
s32 ioMouseGetData(u32 p, mouseData *m) {
    assert(p == 0);
    if (scenario("mouse-map") || scenario("mouse-limit")) {
        m->update = 1;
        m->x_axis = scenario("mouse-limit") ? 127 : 2;
        m->y_axis = scenario("mouse-limit") ? -128 : -1;
        return 0;
    }
    if (scenario("click")) {
        m->update = 1;
        m->buttons = flips == 6 || flips == 10;
        return 0;
    }
    if (scenario("mouse-hold") && flips > 1) return flips == 2 ? 0 : -1;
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
    if (getenv("FRAME") && flips == (getenv("AT") ? (unsigned)atoi(getenv("AT")) : 1u)) {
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


static int initialized, registered;
static padData report;

s32 ioPadInit(u32 max) {
    assert(!initialized && max == MAX_PORT_NUM);
    if (scenario("pad-init")) return -2;
    initialized = 1;
    return 0;
}
s32 ioPadEnd(void) {
    assert(initialized && !registered);
    initialized = 0;
    puts("pad ended");
    return 0;
}
s32 ioPadLddRegisterController(void) {
    assert(initialized && !registered);
    if (scenario("pad-register")) return -3;
    registered = 1;
    return 19;
}
s32 ioPadLddGetPortNo(s32 handle) {
    assert(registered && handle == 19);
    if ((scenario("pad-delay") && flips <= 5) || scenario("pad-timeout") || scenario("pad-cancel"))
        return (s32)PAD_ERROR_INVALID_PARAMETER;
    return scenario("pad-port") ? -4 : 2;
}
u32 ioPadLddDataInsert(s32 handle, padData *data) {
    assert(registered && handle == 19 && data->len == 8 && data->button[1] == 0x74);
    if (scenario("pad-insert") && data->button[3]) return 0x80121101;
    assert(data->button[0] <= 1);
    printf("PS %u %u\n", flips, data->button[0]);
    report = *data;
    printf("send %u %02x/%02x R%u,%u L%u,%u\n", flips, data->button[2], data->button[3],
        data->button[4], data->button[5], data->button[6], data->button[7]);
    return 0;
}
s32 ioPadGetInfo2(padInfo2 *i) {
    assert(initialized);
    if (registered) {
        i->port_status[2] = 1;
        i->device_type[2] = PAD_TYPE_LDD;
    }
    if (scenario("physical")) i->port_status[0] = 1;
    return 0;
}
s32 ioPadGetData(u32 port, padData *data) {
    if (port == 0) {
        assert(scenario("physical"));
        data->len = 8;
        if (flips == 2 || flips == 4) data->button[3] = PAD_CTRL_CROSS;
        if (flips == 8) data->button[3] = PAD_CTRL_TRIANGLE;
        if (flips == 10) data->button[3] = PAD_CTRL_CIRCLE;
        if (flips == 13) data->button[2] = PAD_CTRL_START;
        return 0;
    }
    assert(registered && port == 2);
    if (scenario("pad-read")) return -5;
    *data = report;
    if (scenario("pad-mismatch")) data->button[3] ^= PAD_CTRL_CROSS;
    return 0;
}
s32 ioPadLddUnregisterController(s32 handle) {
    assert(registered && handle == 19);
    assert(!report.button[0] && !report.button[2] && !report.button[3]);
    if (report.len)
        for (int i = 4; i < 8; ++i) assert(report.button[i] == 128);
    registered = 0;
    return 0;
}

int __real_app_frame(App *a, const Inputs *in, int paused);
int __wrap_app_frame(App *a, const Inputs *in, int paused) {
    int quit = __real_app_frame(a, in, paused);
    printf("menu %u screen%d row%d group%d\n", flips, a->screen, a->selected, a->category);
    printf("track %u id=%s mode=%d custom=%d\n", flips, a->title, a->driving, a->dedicated);
    const Pad *p = &a->pad;
    printf("state %u X%d L3%d R2%d L%u,%u R%u,%u key%02x M%d gain%d inv%d\n", flips,
           p->down[CROSS], p->down[L3], p->down[R2], p->lx, p->ly, p->rx, p->ry,
           a->profile.key[CROSS], a->profile.mouse[CROSS], a->profile.gain, a->profile.invert);
    return quit;
}


int test_local_webman(const char *path, char *out, unsigned capacity) {
    static int loaded;
    if (!strcmp(path, "/vshplugin.ps3mapi")) {
        if (scenario("wm-reply") || scenario("wm-stale") || scenario("wm-version")) {
            PluginReply reply = {0, KM_MAJOR, KM_MINOR};
            assert(km_read(KM_PING_FILE, &reply.request, sizeof(reply.request)) == 1);
            if (scenario("wm-stale")) --reply.request;
            if (scenario("wm-version")) --reply.minor;
            assert(km_write(KM_PONG_FILE, &reply, sizeof(reply)));
            LastResult last = "KM | H4-A | Tidak ada perangkat yang ditawarkan USB";
            assert(km_write(KM_LAST_FILE, last, sizeof(last)));
            loaded = 1;
        }
        if (scenario("wm-off")) return 0;
        if (scenario("wm-full")) {
            snprintf(out, capacity, "<table>VSH Plugins<input name=\"unload_slot\" type=\"hidden\" value=\"6\"></table>");
            return 1;
        }
        if (scenario("wm-already")) loaded = 1;
    } else {
        assert(!loaded && (scenario("wm-ok") || scenario("wm-test") || scenario("wm-usb") ||
                           scenario("wm-hid") || scenario("wm-gameonly") || scenario("wm-id")));
        if (scenario("wm-id")) {
            uint8_t request[5];
            assert(km_read(KM_TEST_FILE, request, 5) == 1);
            assert(hid_device_id(request) == 0x1234abcd);
        } else {
            uint8_t mode;
            assert(km_read(KM_TEST_FILE, &mode, 1) == 1);
            assert(mode == (scenario("wm-test") ? KM_TEST_ARMED : scenario("wm-usb") ? KM_USB_ARMED : scenario("wm-hid") ? KM_HID_ARMED :
                            scenario("wm-gameonly") ? 0 : KM_LIVE_ARMED));
        }
        assert(!strcmp(path, "/vshplugin.ps3mapi?load_slot=4&prx=" KM_DIR "km_mapper.sprx"));
        loaded = 1;
        puts("webMAN load request");
    }
    snprintf(out, capacity, "<table>VSH Plugins%s<datalist>km_mapper.sprx</datalist></table>",
             loaded ? ">km_mapper<" : "<input name=\"load_slot\" type=\"hidden\" value=\"4\">");
    return 1;
}
