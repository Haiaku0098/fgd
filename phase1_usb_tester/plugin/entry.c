/* Resident XMB module. Only reads public game metadata and controller APIs. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/moduleexport.h>
#include <sys/file.h>
#include <sys/systime.h>
#include <vsh/vsh.h>
#include <vsh/plugin.h>
#include "session.h"
#include "hid.h"
#include "diagnostics.h"

#ifdef KM_LIVE_ONLY
SYS_MODULE_INFO(km_live, SYS_MODULE_ATTR_EXCLUSIVE_LOAD, KM_MAJOR, KM_MINOR);
#elif defined(KM_PORTABLE)
SYS_MODULE_INFO(km_hid, SYS_MODULE_ATTR_EXCLUSIVE_LOAD, KM_MAJOR, KM_MINOR);
#else
SYS_MODULE_INFO(km_mapper, SYS_MODULE_ATTR_EXCLUSIVE_LOAD, KM_MAJOR, KM_MINOR);
#endif
SYS_MODULE_START(km_start);
SYS_MODULE_STOP(km_stop);

static vsh_plugin_thread worker;
static Session game;

#if defined(KM_PORTABLE) || defined(KM_LIVE_ONLY)
/* USB builds never open files or change startup settings. */
void log_event(const char *format, ...) { (void)format; }
#else
int km_read(const char *path, void *buf, unsigned size) {
    s32 fd;
    if (sysLv2FsOpen(path, SYS_O_RDONLY, &fd, 0, NULL, 0)) return 0;
    sysFSStat info;
    u64 count = 0;
    int ok = sysLv2FsFStat(fd, &info) == 0 && info.st_size == size &&
             sysLv2FsRead(fd, buf, size, &count) == 0 && count == size;
    sysLv2FsClose(fd);
    return ok ? 1 : -1;
}

static int write_file(const char *path, const void *buf, unsigned size, int flags) {
    s32 fd;
    u64 count = 0;
    if (sysLv2FsOpen(path, SYS_O_WRONLY | SYS_O_CREAT | flags, &fd, 0666, NULL, 0)) return 0;
    int ok = sysLv2FsWrite(fd, buf, size, &count) == 0 && count == size;
    return sysLv2FsClose(fd) == 0 && ok;
}

int km_write(const char *path, const void *buf, unsigned size) {
    return write_file(path, buf, size, SYS_O_TRUNC);
}

void log_event(const char *format, ...) {
    /* Bound the diagnostics per load. No keystrokes or mouse coordinates. */
    static unsigned lines;
    if (lines >= 256) return;
    char msg[192];
    va_list ap;
    va_start(ap, format);
    vsnprintf(msg, sizeof(msg)-1, format, ap);
    va_end(ap);
    msg[sizeof(msg)-2] = 0;
    unsigned len = strlen(msg);
    msg[len++] = '\n';
    write_file(KM_LOG, msg, len, lines++ ? SYS_O_APPEND : SYS_O_TRUNC);
}

#endif

void game_notice(const char *message) {
#if !defined(KM_PORTABLE) && !defined(KM_LIVE_ONLY)
    /* Save the last session status even if the XMB overlay is hidden. */
    if (game.pid) remember_notice(message);
#endif
    vshNotify(message);
}

/* Find reports loaded views, not which ones are visible. */
int game_views(void) {
    int views = 0;
    if (paf_view_find("xmb_plugin")) views |= VIEW_XMB;
    if (paf_view_find("osk_plugin")) views |= VIEW_OSK;
    if (paf_view_find("oskconf_plugin")) views |= VIEW_OSKCONF;
    if (paf_view_find("msgdialog_plugin")) views |= VIEW_DIALOG;
    if (paf_view_find("explore_plugin")) views |= VIEW_EXPLORE;
    return views;
}

int game_title(TitleId title) {
    /* game_plugin interface 1, gameInfo (Mysis game_plugin.h, entry 8).
       Convert its 32-bit function descriptor to PSL1GHT's ELFv1 form. */
    u32 view = paf_view_find("game_plugin");
    if (!view) return 0;
    const u32 *api = (const u32 *)(uintptr_t)paf_plugin_get_interface(view, 1);
    if (!api || !api[8] || (api[8] & 3)) return 0;
    const opd32 *info = (const opd32 *)(uintptr_t)api[8];
    if (!info->func || !info->rtoc || (info->func & 3)) return 0;
    opd64 descriptor = { (void *)(uintptr_t)info->func, (void *)(uintptr_t)info->rtoc, 0 };
    typedef int (*GameInfo)(void *);
    uint8_t data[0x120] __attribute__((aligned(16))) = {0};
    ((GameInfo)(void *)&descriptor)(data);
    if (data[13] && data[13] != ' ') return 0;
    memcpy(title, data+4, 9);
    title[9] = 0;
    return 1;
}

static void run(vsh_plugin_thread *t) {
    for (int i = 0; i < 20 && !vshPluginShouldStop(t); ++i) sysUsleep(100000);
    if (vshPluginShouldStop(t)) return;
#ifdef KM_PORTABLE
    portable_begin(&game);
    while (!vshPluginShouldStop(t)) {
        u32 mode = vshmain_get_running_mode();
        if (mode != VSH_RUNNING_XMB && mode != VSH_RUNNING_GAME) break;
        u32 pid = mode == VSH_RUNNING_GAME ? vshmain_get_game_process_id() : 0;
        int ms = portable_step(&game, pid);
        if (!ms) break;
        sysUsleep(ms*1000);
    }
    portable_stop(&game);
#else
#ifdef KM_LIVE_ONLY
    if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return;
    live_begin(&game);
#else
    log_event("KM Mapper VSH v" KM_VERSION " started");
    reply_to_launcher(&game);
    game_notice(game.usb_mode == USB_LIVE ? "KM Mapper v" KM_VERSION " siap | XMB + game" :
                                         "KM Mapper v" KM_VERSION " siap | Buka game PS3");
#endif
    while (!vshPluginShouldStop(t)) {
        u32 mode = vshmain_get_running_mode();
        int ms = 200;
        if (mode == VSH_RUNNING_XMB) ms = session_step(&game, 0);
        else if (mode == VSH_RUNNING_GAME) {
            u32 pid = vshmain_get_game_process_id();
            if (pid) ms = session_step(&game, pid);
            else { session_wait(&game); ms = 50; }
        }
#ifdef KM_LIVE_ONLY
        else break;
        if (!ms) break;
#else
        else session_park(&game);
#endif
        sysUsleep(ms*1000);
    }
    session_stop(&game);
    log_event("Plugin stopped");
#endif
}

int km_start(size_t args, void *argp) {
    (void)args;
    (void)argp;
#if defined(KM_PORTABLE) || defined(KM_LIVE_ONLY)
    if (vshmain_get_running_mode() != VSH_RUNNING_XMB) return SYS_PRX_NO_RESIDENT;
#endif
    return vshPluginThreadStart(&worker, run, 1100, 0x8000, "km_mapper") ?
           SYS_PRX_NO_RESIDENT : SYS_PRX_RESIDENT;
}

int km_stop(size_t args, void *argp) {
    (void)args;
    (void)argp;
    vshPluginThreadStop(&worker);
#ifndef KM_LIVE_ONLY
    /* Do not unload code while the USB service still owns a callback. */
    if (!hid_can_unload()) return SYS_PRX_STOP_FAIL;
    hid_end();
#endif
    return SYS_PRX_STOP_OK;
}
