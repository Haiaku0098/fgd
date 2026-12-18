#include "inputs.h"
#include "diagnostics.h"
#include <stdio.h>
#include <string.h>
#include <io/kb.h>
#include <io/mouse.h>

#define MAX_PORTS 7

static void decode_hid_key(uint16_t raw_code, char *out_buf, size_t buf_size) {
    uint8_t code = (uint8_t)(raw_code & 0xFF);

    if (code >= 0x04 && code <= 0x1D) {
        snprintf(out_buf, buf_size, "%c (HID 0x%02X)", 'A' + (code - 0x04), code);
    } else if (code >= 0x1E && code <= 0x26) {
        snprintf(out_buf, buf_size, "%c (HID 0x%02X)", '1' + (code - 0x1E), code);
    } else {
        switch (code) {
            case 0x27: snprintf(out_buf, buf_size, "0 (HID 0x27)"); break;
            case 0x28: snprintf(out_buf, buf_size, "ENTER (HID 0x28)"); break;
            case 0x29: snprintf(out_buf, buf_size, "ESC (HID 0x29)"); break;
            case 0x2A: snprintf(out_buf, buf_size, "BACKSPACE (HID 0x2A)"); break;
            case 0x2B: snprintf(out_buf, buf_size, "TAB (HID 0x2B)"); break;
            case 0x2C: snprintf(out_buf, buf_size, "SPACE (HID 0x2C)"); break;
            case 0x4F: snprintf(out_buf, buf_size, "RIGHT ARROW (HID 0x4F)"); break;
            case 0x50: snprintf(out_buf, buf_size, "LEFT ARROW (HID 0x50)"); break;
            case 0x51: snprintf(out_buf, buf_size, "DOWN ARROW (HID 0x51)"); break;
            case 0x52: snprintf(out_buf, buf_size, "UP ARROW (HID 0x52)"); break;
            default:   snprintf(out_buf, buf_size, "RAW CODE 0x%04X", raw_code); break;
        }
    }
}

void inputs_init(Inputs *in) {
    memset(in, 0, sizeof(*in));
    in->kb_port = in->mouse_port = -1;
    strcpy(in->last_key, "NONE");
    log_event("[6] Starting keyboard");
    in->kb_init = ioKbInit(MAX_PORTS);
    log_event("ioKbInit=0x%08X, starting mouse", (unsigned)in->kb_init);
    in->mouse_init = ioMouseInit(MAX_PORTS);
    log_event("ioMouseInit=0x%08X", (unsigned)in->mouse_init);
}

static int first_port(const uint8_t *status) {
    for (int p = 0; p < MAX_PORTS; ++p)
        if (status[p]) return p;
    return -1;
}

static int poll_keyboard(Inputs *in) {
    KbInfo info = {0};
    int port = ioKbGetInfo(&info) == 0 ? first_port(info.status) : -1;
    if (in->kb_port != port) {
        in->kb_port = port;
        in->modifiers = 0;
        in->esc_armed = in->kb_mode_ok = 0;
        in->kb_packets = 0;
        strcpy(in->last_key, "NONE");
        if (port >= 0) {
            int raw = ioKbSetCodeType(port, KB_CODETYPE_RAW);
            int packet = ioKbSetReadMode(port, KB_RMODE_PACKET);
            in->kb_mode_ok = (raw == 0 && packet == 0);
            log_event("Keyboard port %d raw=0x%08X packet=0x%08X",
                      port, (unsigned)raw, (unsigned)packet);
        }
    }
    if (port < 0 || !in->kb_mode_ok) return 0;
    KbData data = {0};
    if (ioKbRead(port, &data) || data.nb_keycode < 0 || data.nb_keycode > MAX_KEYCODES)
        return 0;
    in->modifiers = (uint8_t)data.mkey._KbMkeyU.mkeys;
    if (data.nb_keycode > 0) ++in->kb_packets;
    int escape = 0;
    for (int i = 0; i < data.nb_keycode; ++i) {
        uint16_t key = data.keycode[i];
        if (key < 4) continue;
        if (key == KB_RAWKEY_ESCAPE) escape = 1;
        decode_hid_key(key, in->last_key, sizeof(in->last_key));
    }
    /* A keyboard may already report ESC when the app starts or reconnects. */
    if (!escape) in->esc_armed = 1;
    return escape && in->esc_armed;
}

static void poll_mouse(Inputs *in) {
    mouseInfo info = {0};
    int port = ioMouseGetInfo(&info) == 0 ? first_port(info.status) : -1;
    in->dx = in->dy = in->wheel = 0;
    if (in->mouse_port != port) {
        in->mouse_port = port;
        in->buttons = 0;
        in->mouse_packets = 0;
        in->total_x = in->total_y = in->total_wheel = 0;
    }
    if (port < 0) return;
    mouseData data = {0};
    if (ioMouseGetData(port, &data) || !data.update) return;
    ++in->mouse_packets;
    in->buttons = data.buttons;
    in->dx = data.x_axis;
    in->dy = data.y_axis;
    in->wheel = data.wheel;
    in->total_x += in->dx;
    in->total_y += in->dy;
    in->total_wheel += in->wheel;
}

int inputs_poll(Inputs *in) {
    if (!in->kb_init && poll_keyboard(in)) return 1;
    if (!in->mouse_init) poll_mouse(in);
    return 0;
}

void inputs_end(const Inputs *in) {
    if (!in->mouse_init) ioMouseEnd();
    if (!in->kb_init) ioKbEnd();
}
