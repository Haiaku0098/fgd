#include "mapper.h"
#include <io/kb.h>
#include <stdio.h>
#include <string.h>

const char *const action_name[ACTIONS] = {
    "Cross (X)", "Circle (O)", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3",
    "Start", "Select", "PS (Menu)", "D-pad atas", "D-pad kiri", "D-pad bawah", "D-pad kanan",
    "Analog L / Atas", "Analog L / Kiri", "Analog L / Bawah", "Analog L / Kanan",
    "Analog R / Atas", "Analog R / Kiri", "Analog R / Bawah", "Analog R / Kanan"
};

/* GTA V PC-style presets. Both use IJKL when there is no mouse. */
const Profile defaults = {
    .key = {
        KEY_SHIFT, KB_RAWKEY_R, KB_RAWKEY_SPACE, KB_RAWKEY_F,
        KB_RAWKEY_TAB, KB_RAWKEY_Q, KB_RAWKEY_Z, KB_RAWKEY_X,
        KEY_CTRL, KB_RAWKEY_C, KB_RAWKEY_P, KB_RAWKEY_V, KB_RAWKEY_HOME,
        KB_RAWKEY_UP_ARROW, KB_RAWKEY_LEFT_ARROW, KEY_ALT, KB_RAWKEY_E,
        KB_RAWKEY_W, KB_RAWKEY_A, KB_RAWKEY_S, KB_RAWKEY_D,
        KB_RAWKEY_I, KB_RAWKEY_J, KB_RAWKEY_K, KB_RAWKEY_L
    },
    .mouse = { [R2] = 1, [L2] = 2, [R3] = 3 },
    .gain = 8
};

const Profile driving_defaults = {
    .key = {
        KEY_SHIFT, KB_RAWKEY_R, KB_RAWKEY_TAB, KB_RAWKEY_F,
        KB_RAWKEY_Q, KB_RAWKEY_SPACE, KB_RAWKEY_S, KB_RAWKEY_W,
        KB_RAWKEY_E, KB_RAWKEY_C, KB_RAWKEY_P, KB_RAWKEY_V, KB_RAWKEY_HOME,
        KB_RAWKEY_UP_ARROW, KB_RAWKEY_LEFT_ARROW, KEY_ALT, KB_RAWKEY_RIGHT_ARROW,
        0, KB_RAWKEY_A, 0, KB_RAWKEY_D,
        KB_RAWKEY_I, KB_RAWKEY_J, KB_RAWKEY_K, KB_RAWKEY_L
    },
    .mouse = { [CROSS] = 1, [L1] = 2, [R3] = 3 },
    .gain = 8
};

int title_valid(const char *id) {
    if (!id) return 0;
    for (int i = 0; i < 9; ++i) {
        if (!((id[i] >= 'A' && id[i] <= 'Z') || (id[i] >= '0' && id[i] <= '9')))
            return 0;
    }
    return id[9] == 0 && strcmp(id, "KMUSB0001") != 0;
}

int bindable(unsigned key) {
    return key >= 4 && key <= KEY_RGUI;
}

/* Each physical input has at most one target. Exchange occupied slots. */
int bind_input(uint8_t bindings[ACTIONS], int action, uint8_t value) {
    int other = -1;
    if (value) {
        for (int i = 0; i < ACTIONS; ++i) {
            if (i != action && value == bindings[i]) {
                bindings[i] = bindings[action];
                other = i;
                break;
            }
        }
    }
    bindings[action] = value;
    return other;
}

const char *key_name(unsigned k, char text[8]) {
    static const char *const names[256] = {
        [0] = "-", [0x27] = "0", [0x28] = "Enter", [0x29] = "Esc",
        [0x2a] = "Bksp", [0x2b] = "Tab", [0x2c] = "Spasi", [0x2d] = "-/_",
        [0x2e] = "=/+", [0x39] = "Caps", [0x4c] = "Del", [0x4f] = "Kanan",
        [0x50] = "Kiri", [0x51] = "Bawah", [0x52] = "Atas",
        [KEY_CTRL] = "L Ctrl", [KEY_SHIFT] = "L Shift", [KEY_ALT] = "L Alt", [KEY_GUI] = "Meta",
        [KEY_RCTRL] = "R Ctrl", [KEY_RSHIFT] = "R Shift", [KEY_RALT] = "R Alt", [KEY_RGUI] = "R Meta",
        [0x2f] = "[", [0x30] = "]", [0x31] = "\\", [0x32] = "#", [0x33] = ";", [0x34] = "'",
        [0x35] = "`", [0x36] = ",", [0x37] = ".", [0x38] = "/", [0x46] = "PrtSc",
        [0x47] = "Scroll", [0x48] = "Pause", [0x49] = "Ins", [0x4a] = "Home", [0x4b] = "PgUp",
        [0x4d] = "End", [0x4e] = "PgDn", [0x53] = "NumLock", [0x54] = "Num /", [0x55] = "Num *",
        [0x56] = "Num -", [0x57] = "Num +", [0x58] = "Num Ent", [0x62] = "Num 0", [0x63] = "Num ."
    };
    if (k < 256 && names[k]) return names[k];
    if (k >= 4 && k <= 29) snprintf(text, 8, "%c", 'A' + (int)k - 4);
    else if (k >= 30 && k <= 38) snprintf(text, 8, "%u", k - 29);
    else if (k >= 58 && k <= 69) snprintf(text, 8, "F%u", k - 57);
    else if (k >= 89 && k <= 97) snprintf(text, 8, "Num %u", k - 88);
    else snprintf(text, 8, "0x%02X", k & 255);
    return text;
}

void neutral_pad(Pad *pad) {
    memset(pad, 0, sizeof(*pad));
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
}

static uint8_t axis(int negative, int positive, int mouse) {
    int value = 128 + mouse;
    if (negative || positive) return negative == positive ? 128 : negative ? 0 : 255;
    return value < 0 ? 0 : value > 255 ? 255 : value;
}

void map_pad(Pad *pad, const Profile *p, const Inputs *in) {
    uint8_t *d = pad->down;
    for (int i = 0; i < ACTIONS; ++i) {
        int b = p->mouse[i];
        d[i] = (p->key[i] && in->keys[p->key[i]]) ||
               (b && (in->buttons & (1u << (b - 1))));
    }
    if (d[DP_LEFT] && d[DP_RIGHT]) d[DP_LEFT] = d[DP_RIGHT] = 0;
    if (d[DP_UP] && d[DP_DOWN]) d[DP_UP] = d[DP_DOWN] = 0;
    int x = in->dx, y = in->dy;
    if (x*x + y*y <= p->deadzone * p->deadzone) x = y = 0;
    x *= p->gain;
    y *= p->invert ? -p->gain : p->gain;
    pad->lx = axis(d[LS_LEFT], d[LS_RIGHT], p->mouse_target == 1 ? x : 0);
    pad->ly = axis(d[LS_UP], d[LS_DOWN], p->mouse_target == 1 ? y : 0);
    pad->rx = axis(d[RS_LEFT], d[RS_RIGHT], p->mouse_target == 0 ? x : 0);
    pad->ry = axis(d[RS_UP], d[RS_DOWN], p->mouse_target == 0 ? y : 0);
}
