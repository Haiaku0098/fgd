#include "session.h"
#include "hid.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <lv2/systime.h>
#include <stdio.h>
#include <string.h>

/* F8 has its own short-lived input path. No keyboard-library polling,
   no mouse, no automatic demo. Leave the physical pad available for exit. */
void hid_step(Session *s) {
    Pad pad;
    neutral_pad(&pad);
    int64_t now = sysGetSystemTime();
    TitleId id = {0};
    HidStatus status = HID_IDLE;
    if (s->hid_state >= HID_NONE) return;
    if (s->output.port != 0 || !game_title(id) || strcmp(id, KM_TEST_ID) ||
        ioPadLddGetPortNo(s->output.handle) != 0) {
        status = HID_MENU;
    } else if (now - s->hid_start < 1800000) {
        virtual_send(&s->output, &pad);
        return;
    } else if (game_views() & ~VIEW_DIALOG) {
        status = HID_MENU;
    } else if (!s->hid_state) {
        status = hid_begin(now);
    } else {
        status = hid_poll(now, &pad);
    }
    if (status >= HID_NONE) hid_end();
    virtual_send(&s->output, &pad);
    if (s->output.failed || (int)status == s->hid_state) return;
    s->hid_state = status;
    log_event("HID status=%d", (int)status);
    char error[96];
    switch (status) {
    case HID_WAIT: game_notice("KM | H1 | Stik P1 | Pasang keyboard sekarang, tunggu H2"); break;
    case HID_READY: game_notice("KM | H2 | Keyboard HID siap | Coba W A S D"); break;
    case HID_MOVED: game_notice("KM | H3 | Arah diterima stik | Lihat analog kiri"); break;
    case HID_NONE: game_notice("KM | H4 | PS3 belum memberi driver akses ke keyboard HID"); break;
    case HID_ERROR:
        snprintf(error, sizeof(error), "KM | H5 | USB gagal %08X", hid_error());
        game_notice(error);
        break;
    case HID_LEFT: game_notice("KM | H6 | Keyboard dilepas | Uji selesai"); break;
    case HID_TIMEOUT: game_notice("KM | H7 | Uji HID 45 detik selesai"); break;
    case HID_BAD: game_notice("KM | H8 | Format laporan USB tidak sesuai"); break;
    case HID_MENU: game_notice("KM | H9 | Uji batal | Cek P1, Gamepad Test dan menu PS"); break;
    default: break;
    }
}
