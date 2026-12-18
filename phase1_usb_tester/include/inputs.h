#ifndef KM_INPUTS_H
#define KM_INPUTS_H
#include <stdint.h>

typedef struct {
    int kb_init, mouse_init;
    int kb_port, mouse_port;
    int kb_mode_ok, esc_armed;
    char last_key[64];
    uint8_t modifiers, buttons;
    int8_t dx, dy, wheel;
    int64_t total_x, total_y, total_wheel;
    uint32_t kb_packets, mouse_packets;
} Inputs;

void inputs_init(Inputs *in);
int inputs_poll(Inputs *in);
void inputs_end(const Inputs *in);

#endif
