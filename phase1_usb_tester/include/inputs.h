#ifndef KM_INPUTS_H
#define KM_INPUTS_H
#include <stdint.h>

typedef struct {
    int kb_init, mouse_init;
    int pad_init, pad_port;
    uint16_t pad_buttons;
    uint8_t connected_pads, virtual_pads, ports_valid;
    int kb_port, mouse_port;
    int kb_mode_ok, esc_armed, kb_result;
    int char_mode, char_unavailable;
    uint8_t last_modifiers;
    char last_key[64];
    uint8_t modifiers, buttons;
    uint8_t keys[256];
    int8_t dx, dy, wheel;
    int64_t total_x, total_y, total_wheel;
    uint32_t kb_packets, mod_changes, mouse_packets;
} Inputs;

int keyboard_report(Inputs *in, int port);
void inputs_init(Inputs *in);
void inputs_poll(Inputs *in, int virtual_port, int capture);
void inputs_end(const Inputs *in);

#endif
