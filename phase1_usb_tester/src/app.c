#include "app.h"
#include "launcher.h"
#include "diagnostics.h"
#include <io/kb.h>
#include <io/pad.h>
#include <lv2/systime.h>
#include <string.h>

const int category_start[CATEGORIES] = { CROSS, LS_UP, DP_UP, CROSS };
const int category_size[CATEGORIES] = { ACTIONS, 8, 4, DP_UP - CROSS };

static void open_profile(App *a) {
    int loaded = load_profile(&a->profile, a->title, a->driving);
    log_event("Mapper profile=%d mode=%d", loaded, a->driving);
    a->saved = a->profile;
    a->dedicated = loaded == 1;
    a->swapped = -1;
    a->notice = loaded < 0 ? "Profil rusak. Memakai cadangan atau bawaan." : NULL;
}

void app_init(App *a) {
    memset(a, 0, sizeof(*a));
    virtual_init(&a->output);
    neutral_pad(&a->pad);
    open_profile(a);
}

static int save(App *a) {
    int ok = save_profile(&a->profile, a->title, a->driving);
    if (ok) { a->saved = a->profile; a->dedicated = 1; }
    a->notice = ok ? "Profil tersimpan" : "Gagal menyimpan. Coba F2 lagi.";
    log_event("Mapper save %s", ok ? "OK" : "failed");
    return ok;
}

static int any_pressed(const Inputs *in) {
    if (in->buttons || in->pad_buttons) return 1;
    for (int i = 4; i <= KEY_RGUI; ++i) if (in->keys[i]) return 1;
    return 0;
}

static void assign_key(App *a, unsigned key) {
    a->swapped = bind_input(a->profile.key, a->selected, key);
    a->screen = EDIT;
    a->notice = NULL;
}

static void capture(App *a, const Inputs *in) {
    /* A modifier can arrive with a regular key in one event. Prefer the
       modifier, so holding Shift while tapping Space cannot bind Space
       when its report includes the Shift bit. */
    for (int k = KEY_CTRL; k <= KEY_RGUI; ++k) {
        if (in->keys[k] && !a->previous[k]) {
            assign_key(a, k);
            return;
        }
    }
    for (int k = 4; k < KEY_CTRL; ++k) {
        if (!in->keys[k] || a->previous[k]) continue;
        assign_key(a, k);
        return;
    }
    for (int i = 0; i < 8; ++i) {
        if (in->buttons & ~a->previous_buttons & (1u << i)) {
            a->swapped = bind_input(a->profile.mouse, a->selected, i + 1);
            a->screen = EDIT;
            a->notice = NULL;
            return;
        }
    }
}

#define HIT(k) (in->keys[KB_RAWKEY_##k] && !a->previous[KB_RAWKEY_##k])

#define PAD(mask) (in->pad_buttons & ~a->previous_pad & (mask))
#define ACCEPT (HIT(ENTER) || PAD(PAD_CTRL_CROSS << 8))
#define BACK (HIT(ESCAPE) || PAD(PAD_CTRL_CIRCLE << 8))
#define SAVE (HIT(F2) || PAD(PAD_CTRL_TRIANGLE << 8))

/* Assigned function keys play normally. Ctrl + Alt restores the shortcuts. */
static int shortcut(const App *a, const Inputs *in, uint8_t key) {
    if (!in->keys[key] || a->previous[key]) return 0;
    return !memchr(a->profile.key, key, ACTIONS) || (in->keys[KEY_CTRL] && in->keys[KEY_ALT]);
}

static int can_switch(App *a) {
    if (!memcmp(&a->profile, &a->saved, sizeof(Profile))) return 1;
    a->notice = "Simpan dulu dengan F2 sebelum berganti profil.";
    return 0;
}

static void choose_game(App *a, const char *id) {
    strcpy(a->title, id);
    a->category = ALL;
    a->selected = CROSS;
    open_profile(a);
    a->screen = EDIT;
    a->wait_release = 1;
    if (*id && !a->dedicated && !a->notice)
        a->notice = "Profil baru. F3 untuk preset GTA V PC, F2 untuk menyimpan.";
}

static void game_picker(App *a, const Inputs *in) {
    if (BACK) {
        a->screen = a->screen == TYPE_ID ? PROFILES : LIVE;
        a->notice = NULL;
        a->wait_release = 1;
        return;
    }
    if (a->screen == TYPE_ID) {
        size_t len = strlen(a->typed);
        if (ACCEPT) {
            if (title_valid(a->typed)) choose_game(a, a->typed);
            else a->notice = "Title ID harus 9 huruf atau angka. Cek kembali.";
        } else if (HIT(BS) && len) {
            a->typed[len-1] = 0;
            a->notice = NULL;
        } else if (len < 9) {
            for (int k = KB_RAWKEY_A; k <= KB_RAWKEY_0; ++k) {
                if (!in->keys[k] || a->previous[k]) continue;
                a->typed[len] = k <= KB_RAWKEY_Z ? 'A'+k-KB_RAWKEY_A :
                                k == KB_RAWKEY_0 ? '0' : '1'+k-KB_RAWKEY_1;
                a->typed[len+1] = 0;
                a->notice = NULL;
                break;
            }
        }
        return;
    }
    int n = a->game_count + 2;
    if (HIT(UP_ARROW) || PAD(PAD_CTRL_UP)) a->game_row = (a->game_row+n-1)%n;
    else if (HIT(DOWN_ARROW) || PAD(PAD_CTRL_DOWN)) a->game_row = (a->game_row+1)%n;
    else if (ACCEPT) {
        if (!a->game_row) choose_game(a, "");
        else if (a->game_row == 1) {
            memset(a->typed, 0, sizeof(a->typed));
            a->screen = TYPE_ID;
        } else choose_game(a, a->games.ids[a->game_row-2]);
    }
}

/* In the picker, the low two bits are the row and bit 2 of the
   usage offset selects the right-hand column. No modifier input needed. */
static void pick_modifier(App *a, const Inputs *in) {
    if (BACK || HIT(F4)) a->screen = EDIT;
    else if (ACCEPT) assign_key(a, a->modifier);
    else if (HIT(LEFT_ARROW) || HIT(RIGHT_ARROW) || PAD(PAD_CTRL_LEFT | PAD_CTRL_RIGHT))
        a->modifier ^= 4;
    else if (HIT(UP_ARROW) || PAD(PAD_CTRL_UP))
        a->modifier += (a->modifier & 3) == 0 ? 2 : -1;
    else if (HIT(DOWN_ARROW) || PAD(PAD_CTRL_DOWN))
        a->modifier += (a->modifier & 3) == 2 ? -2 : 1;
}

static void edit(App *a, const Inputs *in) {
    if (BACK || HIT(F1)) {
        a->screen = LIVE;
        a->wait_release = 1;
        a->notice = NULL;
        return;
    }
    Profile *p = &a->profile;
    int row = a->selected;
    int start = category_start[a->category], count = category_size[a->category];
    if (HIT(UP_ARROW) || PAD(PAD_CTRL_UP))
        row = start + (row - start + count - 1) % count;
    else if (HIT(DOWN_ARROW) || PAD(PAD_CTRL_DOWN))
        row = start + (row - start + 1) % count;
    else if (HIT(LEFT_ARROW) || PAD(PAD_CTRL_L1 << 8) || PAD(PAD_CTRL_LEFT)) {
        a->category = (a->category + CATEGORIES - 1) % CATEGORIES;
        row = category_start[a->category];
    } else if (HIT(RIGHT_ARROW) || PAD(PAD_CTRL_R1 << 8) || PAD(PAD_CTRL_RIGHT)) {
        a->category = (a->category + 1) % CATEGORIES;
        row = category_start[a->category];
    } else if (ACCEPT) {
        a->screen = CAPTURE;
        a->wait_release = 1;
        a->held_mods = in->modifiers;
    } else if (HIT(F4) || PAD(PAD_CTRL_R3)) {
        unsigned key = p->key[row];
        a->modifier = (key >= KEY_CTRL && key <= KEY_RALT && key != KEY_GUI) ? key : KEY_CTRL;
        a->screen = MODIFIER;
    } else if (HIT(DELETE)) p->key[row] = 0;
    else if (HIT(BS)) p->mouse[row] = 0;
    else if (SAVE) { a->swapped = -1; save(a); return; }
    else if (HIT(F3) || PAD(PAD_CTRL_SQUARE << 8)) a->screen = RESET;
    else if (HIT(F6)) p->invert ^= 1;
    else if (HIT(F7) && p->deadzone > 0) --p->deadzone;
    else if (HIT(F8) && p->deadzone < 10) ++p->deadzone;
    else if (HIT(F9)) p->mouse_target = (p->mouse_target + 1) % 3;
    else if (HIT(F12)) {
        a->swapped = bind_input(p->key, row, KB_RAWKEY_ESCAPE);
        a->notice = "Esc dipasang. Ctrl + Alt + Esc untuk keluar.";
        return;
    }
    else if (HIT(MINUS) && p->gain > 1) --p->gain;
    else if (HIT(EQUAL_101) && p->gain < MAX_GAIN) ++p->gain;
    else return;
    a->selected = row;
    a->notice = NULL;
    a->swapped = -1;
}

static void edit_usb_id(App *a, const Inputs *in) {
    size_t len = strlen(a->usb_id);
    if (HIT(DELETE)) a->usb_id[0] = 0;
    else if (HIT(BS) && len) a->usb_id[len - 1] = 0;
    else if (len < 8) {
        for (int k = KB_RAWKEY_A; k <= KB_RAWKEY_0; ++k) {
            if (!in->keys[k] || a->previous[k] || (k > KB_RAWKEY_F && k < KB_RAWKEY_1)) continue;
            a->usb_id[len] = k <= KB_RAWKEY_F ? 'A' + k - KB_RAWKEY_A :
                             k == KB_RAWKEY_0 ? '0' : '1' + k - KB_RAWKEY_1;
            a->usb_id[len + 1] = 0;
            break;
        }
    }
}

static void open_launcher(App *a) {
    a->notice = NULL;
    a->webman_status = NULL;
    a->launch_mode = KM_LIVE_ARMED;
    a->confirmed = 0;
    a->ping = 0;
    a->last_result[0] = 0;
    if (km_read(KM_LAST_FILE, a->last_result, sizeof(a->last_result)) != 1) a->last_result[0] = 0;
    a->last_result[sizeof(a->last_result)-1] = 0;
    for (char *p = a->last_result; *p; ++p)
        if ((unsigned char)*p < 32 || (unsigned char)*p > 126) *p = ' ';
    a->screen = LAUNCH;
}

static void poll_launcher(App *a) {
    if (!a->ping) return;
    int64_t now = sysGetSystemTime();
    if (now < a->ping_next) return;
    a->ping_next = now + 200000;
    PluginReply reply;
    if (km_read(KM_PONG_FILE, &reply, sizeof(reply)) == 1 && reply.request == a->ping) {
        a->confirmed = reply.major == KM_MAJOR && reply.minor == KM_MINOR;
        if (!a->confirmed) a->notice = "M3 | Versi plugin berbeda. Restart PS3 secara normal.";
        else if (a->launch_mode == KM_LIVE_ARMED)
            a->notice = "M1 | Plugin v" KM_VERSION " siap. Tekan Esc dua kali. Keyboard tetap terpasang.";
        else a->notice = "M1 | Plugin v" KM_VERSION " siap. Tekan Esc dua kali lalu buka game.";
        log_event("VSH replied v%u.%u", (unsigned)reply.major, (unsigned)reply.minor);
        a->ping = 0;
    } else if (now >= a->ping_until) {
        log_event("No VSH confirmation after launch");
        a->notice = "M2 | Plugin belum menjawab. Cek webMAN dan versi plugin.";
        a->ping = 0;
    }
}

static void launch(App *a) {
    uint8_t request[5] = {a->launch_mode}, saved[5];
    unsigned size = 1;
    if (a->launch_mode == KM_HID_ARMED && a->usb_id[0]) {
        if (strlen(a->usb_id) != 8) return;
        for (int i = 0; i < 8; ++i) {
            char c = a->usb_id[i];
            unsigned n = c <= '9' ? c - '0' : c - 'A' + 10;
            request[1 + i / 2] |= n << (i % 2 ? 0 : 4);
        }
        if (!hid_device_id(request)) {
            a->notice = "VID atau PID tidak valid. Tekan Esc dan ulangi F9.";
            return;
        }
        size = sizeof(request);
    }
    virtual_close(&a->output);
    if (!km_write(KM_TEST_FILE, request, size) ||
        km_read(KM_TEST_FILE, saved, size) != 1 || memcmp(request, saved, size))
        a->notice = "Mode plugin gagal disimpan. Cek ruang penyimpanan.";
    else {
        log_event("Launch mode verified=%02X", (unsigned)a->launch_mode);
        a->ping = (uint64_t)sysGetSystemTime() + 1;
        PluginReply prior;
        if (km_read(KM_PONG_FILE, &prior, sizeof(prior)) == 1 && prior.request == a->ping)
            ++a->ping;
        if (!km_write(KM_PING_FILE, &a->ping, sizeof(a->ping))) {
            a->ping = 0;
            a->notice = "M4 | Permintaan cek plugin gagal disimpan.";
            return;
        }
        a->notice = a->webman_status = launch_game_mapper();
        log_event("webMAN | %s", a->notice);
        a->ping_next = sysGetSystemTime();
        a->ping_until = a->ping_next + 8000000;
    }
}

int app_frame(App *a, const Inputs *in, int paused) {
    int quit = 0;
    neutral_pad(&a->pad);
    a->paused = paused;
    if (paused) {
        a->wait_release = 1;
        if (a->screen == CAPTURE || a->screen == RESET || a->screen == MODIFIER) a->screen = EDIT;
    } else if (a->wait_release) {
        a->wait_release = any_pressed(in);
        /* Some reports update only mkey, leaving the previous Enter/X
           down. Take a new modifier even when no neutral frame arrived.
           Never bind a modifier held before entering capture. */
        if (a->screen == CAPTURE) {
            a->held_mods &= in->modifiers;
            if (in->modifiers && !a->held_mods && !in->buttons &&
                !(in->pad_buttons & ~(PAD_CTRL_CROSS << 8))) {
                int other = 0;
                for (int k = 4; k < KEY_CTRL; ++k)
                    if (k != KB_RAWKEY_ENTER && in->keys[k]) other = 1;
                if (!other) {
                    assign_key(a, KEY_CTRL + __builtin_ctz((unsigned)in->modifiers));
                    a->wait_release = 0;
                }
            }
        }
    } else if (a->screen == MODIFIER) {
        pick_modifier(a, in);
    } else if (a->screen == LAUNCH) {
        poll_launcher(a);
        if (BACK) {
            a->screen = LIVE;
            a->wait_release = 1;
            a->notice = NULL;
        } else if (!a->notice && HIT(F5)) {
            a->launch_mode = a->launch_mode ? 0 : KM_LIVE_ARMED;
        } else if (!a->notice && (HIT(F6) || PAD(PAD_CTRL_SQUARE << 8))) {
            a->launch_mode = a->launch_mode == KM_TEST_ARMED ? KM_LIVE_ARMED : KM_TEST_ARMED;
        } else if (!a->notice && HIT(F7)) {
            a->launch_mode = a->launch_mode == KM_USB_ARMED ? KM_LIVE_ARMED : KM_USB_ARMED;
        } else if (!a->notice && HIT(F8)) {
            a->launch_mode = a->launch_mode == KM_HID_ARMED ? KM_LIVE_ARMED : KM_HID_ARMED;
            a->usb_id[0] = 0;
        } else if (ACCEPT && !a->notice) launch(a);
        else if (!a->notice && a->launch_mode == KM_HID_ARMED) edit_usb_id(a, in);
    } else if (a->screen == PROFILES || a->screen == TYPE_ID) {
        game_picker(a, in);
    } else if (a->screen == CAPTURE) {
        if (BACK) { a->screen = EDIT; a->notice = NULL; }
        else if (PAD(PAD_CTRL_R3)) { a->screen = MODIFIER; a->modifier = KEY_CTRL; }
        else capture(a, in);
    } else if (a->screen == RESET) {
        if (ACCEPT) {
            a->profile = a->driving ? driving_defaults : defaults;
            a->screen = EDIT;
            a->notice = "Profil bawaan diterapkan";
        } else if (BACK) a->screen = EDIT;
    } else if (a->screen == QUIT) {
        if (BACK) a->screen = LIVE;
        else if (HIT(DELETE)) quit = 1;
        else if (SAVE) {
            quit = save(a);
            if (!quit) a->screen = EDIT;
        }
    } else if ((a->screen == EDIT && HIT(F10)) ||
               (a->screen == LIVE && (shortcut(a, in, KB_RAWKEY_F10) || PAD(PAD_CTRL_SELECT)))) {
        if (can_switch(a)) {
            a->game_count = title_list(&a->games);
            a->game_row = 0;
            a->notice = NULL;
            a->screen = PROFILES;
        }
    } else if ((a->screen == EDIT && HIT(F11)) ||
               (a->screen == LIVE && shortcut(a, in, KB_RAWKEY_F11))) {
        if (can_switch(a)) {
            a->driving ^= 1;
            open_profile(a);
            a->wait_release = 1;
        }
    } else if (a->screen == EDIT) {
        edit(a, in);
    } else if (a->screen == USB) {
        if (HIT(F4) || BACK) { a->screen = LIVE; a->wait_release = 1; }
    } else if (shortcut(a, in, KB_RAWKEY_F9) || PAD(PAD_CTRL_TRIANGLE << 8)) {
        if (can_switch(a)) open_launcher(a);
    } else if (shortcut(a, in, KB_RAWKEY_F2) && memcmp(&a->profile, &a->saved, sizeof(Profile))) {
        save(a);
    } else if (shortcut(a, in, KB_RAWKEY_ESCAPE)) {
        if (memcmp(&a->profile, &a->saved, sizeof(Profile))) a->screen = QUIT;
        else quit = 1;
    } else if (shortcut(a, in, KB_RAWKEY_F1) || PAD(PAD_CTRL_CROSS << 8)) {
        a->screen = EDIT;
        a->swapped = -1;
        a->notice = NULL;
    } else if (shortcut(a, in, KB_RAWKEY_F4)) a->screen = USB;
    else {
        if (shortcut(a, in, KB_RAWKEY_F5) || PAD(PAD_CTRL_START)) {
            if (a->output.initialized) virtual_close(&a->output);
            else virtual_open(&a->output, in->pad_init);
        }
        map_pad(&a->pad, &a->profile, in);
    }
    memcpy(a->previous, in->keys, sizeof(a->previous));
    a->previous_buttons = in->buttons;
    a->previous_pad = in->pad_buttons;
    if (virtual_ready(&a->output)) virtual_send(&a->output, &a->pad);
    return quit;
}
