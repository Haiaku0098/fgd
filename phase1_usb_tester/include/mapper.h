#ifndef KM_MAPPER_H
#define KM_MAPPER_H

#include "inputs.h"

/* The order is part of the KMP1 profile format. */
enum Action {
    CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1, L2, R2, L3, R3, START, SELECT,
    DP_UP, DP_LEFT, DP_DOWN, DP_RIGHT,
    LS_UP, LS_LEFT, LS_DOWN, LS_RIGHT, RS_UP, RS_LEFT, RS_DOWN, RS_RIGHT,
    ACTIONS
};
enum { KEY_CTRL = 0xe0, KEY_SHIFT, KEY_ALT, KEY_GUI, KEY_RCTRL, KEY_RSHIFT, KEY_RALT, KEY_RGUI, MAX_GAIN = 20 };

typedef struct {
    uint8_t key[ACTIONS], mouse[ACTIONS];  /* HID code or 0, mouse button 1..8 or 0 */
    uint8_t gain, invert, deadzone, mouse_target;  /* 0 right, 1 left, 2 disabled */
} Profile;

typedef struct {
    uint8_t down[ACTIONS];
    uint8_t lx, ly, rx, ry;
} Pad;

extern const char *const action_name[ACTIONS];
extern const Profile defaults;
int bindable(unsigned key);
int bind_input(uint8_t bindings[ACTIONS], int action, uint8_t value);
void map_pad(Pad *pad, const Profile *profile, const Inputs *in);
void neutral_pad(Pad *pad);
const char *key_name(unsigned key, char text[8]);

/* Missing profile = 0, valid = 1, invalid = -1. */
int load_profile(Profile *profile);
int save_profile(const Profile *profile);

#endif
