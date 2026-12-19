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
        status = hid_begin(now, s->hid_usb_id);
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
    case HID_WAIT:
        game_notice(s->hid_usb_id ? "KM | H1 | P1 VID/PID | Pasang keyboard sekarang" :
                                    "KM | H1 | P1 Auto | Pasang keyboard sekarang");
        break;
    case HID_READY: game_notice("KM | H2 | Coba WASD, Ctrl, Shift dan Alt"); break;
    case HID_MOVED: game_notice("KM | H3 | Input dikirim ke P1 | Lihat Gamepad Test"); break;
    case HID_NONE:
        switch (hid_reason()) {
        case 'A': game_notice("KM | H4-A | Tidak ada perangkat yang ditawarkan USB"); break;
        case 'B': game_notice("KM | H4-B | Deskripsi USB tidak lengkap"); break;
        case 'C': game_notice("KM | H4-C | Hanya perangkat non-HID atau campuran"); break;
        case 'D': game_notice("KM | H4-D | HID ada, mode Boot Keyboard tidak ada"); break;
        case 'E': game_notice("KM | H4-E | Keyboard cocok, belum diserahkan PS3"); break;
        case 'F': game_notice("KM | H4-F | Antarmuka berubah saat penyambungan"); break;
        }
        break;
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
