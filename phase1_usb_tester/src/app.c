#include "app.h"
#include "diagnostics.h"
#include <io/kb.h>
#include <io/pad.h>
#include <string.h>

const int category_start[CATEGORIES] = { CROSS, LS_UP, DP_UP, CROSS };
const int category_size[CATEGORIES] = { ACTIONS, 8, 4, 12 };

void app_init(App *a) {
    memset(a, 0, sizeof(*a));
    virtual_init(&a->output);
    neutral_pad(&a->pad);
    int loaded = load_profile(&a->profile);
    log_event("Mapper profile=%d", loaded);
    a->saved = a->profile;
    a->swapped = -1;
    if (loaded < 0) a->notice = "Profil rusak. Memakai bawaan.";
}

static int save(App *a) {
    int ok = save_profile(&a->profile);
    if (ok) a->saved = a->profile;
    a->notice = ok ? "Profil tersimpan" : "Gagal menyimpan. Coba F2 lagi.";
    log_event("Mapper save %s", ok ? "OK" : "failed");
    return ok;
}

static int any_pressed(const Inputs *in) {
    if (in->buttons || in->pad_buttons) return 1;
    for (int i = 4; i <= KEY_RGUI; ++i) if (in->keys[i]) return 1;
    return 0;
}

static void capture(App *a, const Inputs *in) {
    for (int k = 4; k <= KEY_RGUI; ++k) {
        if (!in->keys[k] || a->previous[k]) continue;
        a->swapped = bind_input(a->profile.key, a->selected, k);
        a->screen = EDIT;
        a->notice = NULL;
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
    } else if (ACCEPT) { a->screen = CAPTURE; a->wait_release = 1; }
    else if (HIT(DELETE)) p->key[row] = 0;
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

int app_frame(App *a, const Inputs *in, int paused) {
    int quit = 0;
    neutral_pad(&a->pad);
    a->paused = paused;
    if (paused) {
        a->wait_release = 1;
        if (a->screen == CAPTURE || a->screen == RESET) a->screen = EDIT;
    } else if (a->wait_release) {
        a->wait_release = any_pressed(in);
    } else if (a->screen == CAPTURE) {
        if (BACK) { a->screen = EDIT; a->notice = NULL; }
        else capture(a, in);
    } else if (a->screen == RESET) {
        if (ACCEPT) {
            a->profile = defaults;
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
    } else if (a->screen == EDIT) {
        edit(a, in);
    } else if (a->screen == USB) {
        if (HIT(F4) || BACK) { a->screen = LIVE; a->wait_release = 1; }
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
    virtual_send(&a->output, &a->pad);
    return quit;
}
