/* USB-only test. This build has no launcher, profile IO or keyboard polling
   on the XMB. It can run once, for the first foreground GMPADTEST only. */
#include "session.h"
#include "hid.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <lv2/systime.h>
#include <stdio.h>
#include <string.h>

void portable_begin(Session *s) {
    memset(s, 0, sizeof(*s));
    virtual_init(&s->output);
    s->start_us = sysGetSystemTime();
    game_notice("KM HID v" KM_VERSION " siap | Buka Gamepad Test dalam 2 menit | Tunggu H1");
}

void portable_stop(Session *s) {
    if (s->disabled) return;
    s->disabled = 1;
    virtual_close(&s->output);
    if (s->hid_state) hid_end();
    if (s->own_pad) ioPadEnd();
    s->active = 0;
}

static int finish(Session *s, const char *message) {
    portable_stop(s);
    if (message) game_notice(message);
    return 0;
}

int portable_step(Session *s, uint32_t pid) {
    if (s->disabled) return 0;
    if (s->pid && pid != s->pid) return finish(s, NULL);
    int64_t now = sysGetSystemTime();
    if (!pid) {
        if (now - s->start_us >= 120000000)
            return finish(s, "KM HID | Waktu tunggu Gamepad Test habis");
        return 150;
    }
    if (!s->pid) {
        s->pid = pid;
        s->start_us = now;
    }
    if (!s->active) {
        TitleId id = {0};
        if (now - s->start_us >= 10000000)
            return finish(s, "KM HID | H9 | ID aplikasi tidak terbaca");
        if (!game_title(id)) {
            s->attempts = 0;
            return 100;
        }
        if (strcmp(id, KM_TEST_ID))
            return finish(s, "KM HID | H9 | Hanya untuk Gamepad Test");
        if (++s->attempts < 2) return 100;
        memcpy(s->title, id, sizeof(id));
        padInfo2 pad = {0};
        int rc = 0;
        if (ioPadGetInfo2(&pad)) {
            rc = ioPadInit(MAX_PORT_NUM);
            s->own_pad = !rc;
            if (rc && !ioPadGetInfo2(&pad)) rc = 0;
        }
        s->active = 1;
        virtual_open(&s->output, rc);
    }
    if (virtual_ready(&s->output)) {
        if (s->output.port != 0)
            return finish(s, "KM HID | H9 | P1 tidak tersedia | Pindahkan stik fisik ke P2");
        if (!s->ticks) {
            s->ticks = 1;
            s->hid_start = now;
        }
        hid_step(s);
        if (s->hid_state >= HID_NONE) return finish(s, NULL);
    }
    if (s->output.failed) {
        char msg[80];
        snprintf(msg, sizeof(msg), "KM HID | LDD %s %08X", s->output.failed, s->output.error);
        return finish(s, msg);
    }
    return 10;
}
