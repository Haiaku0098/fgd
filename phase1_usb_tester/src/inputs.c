#include "inputs.h"
#include "mapper.h"
#include "diagnostics.h"
#include <stdio.h>
#include <string.h>
#include <io/kb.h>
#include <io/mouse.h>
#include <io/pad.h>

#define MAX_PORTS 7

#ifndef KM_VSH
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
            case 0x4A: snprintf(out_buf, buf_size, "HOME (HID 0x4A)"); break;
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
    in->kb_port = in->mouse_port = in->pad_port = -1;
    strcpy(in->last_key, "NONE");
    log_event("[6] Starting keyboard");
    in->kb_init = ioKbInit(MAX_PORTS);
    log_event("ioKbInit=0x%08X, starting mouse", (unsigned)in->kb_init);
    in->mouse_init = ioMouseInit(MAX_PORTS);
    log_event("ioMouseInit=0x%08X", (unsigned)in->mouse_init);
    in->pad_init = ioPadInit(MAX_PORT_NUM);
    log_event("ioPadInit=0x%08X", (unsigned)in->pad_init);
}

static int first_port(const uint8_t *status) {
    for (int p = 0; p < MAX_PORTS; ++p)
        if (status[p]) return p;
    return -1;
}

#endif

static void release_keys(Inputs *in) {
    memset(in->keys, 0, sizeof(in->keys));
    in->modifiers = 0;
}

int keyboard_report(Inputs *in, int port) {
    KbData data = {0};
    in->kb_result = ioKbRead(port, &data);
    if (in->kb_result || data.nb_keycode < 0 || data.nb_keycode > MAX_KEYCODES) {
        release_keys(in);
        return 0;
    }
    /* In PACKET mode a report replaces the whole chord. A NO_EVENT
       report releases the last key. A zero count means no new report. */
    uint8_t prev_mods = in->modifiers;
    uint8_t mods = (uint8_t)data.mkey._KbMkeyU.mkeys;
    if (data.nb_keycode > 0) {
        ++in->kb_packets;
        release_keys(in);
        for (int i = 0; i < data.nb_keycode; ++i) {
            unsigned key = data.keycode[i];
            if (!key) continue;
            if (key < 4) { release_keys(in); return 0; } /* HID rollover */
            /* A RAW packet may also contain an explicit modifier usage.
               Merge both forms without ever treating L and R as one key. */
            unsigned usage = key & ~KB_RAWDAT;
            if (usage >= KEY_CTRL && usage <= KEY_RGUI) {
                mods |= 1u << (usage - KEY_CTRL);
                continue;
            }
            if (key >= KEY_CTRL) continue;
            in->keys[key] = 1;
#ifndef KM_VSH
            decode_hid_key(key, in->last_key, sizeof(in->last_key));
#endif
        }
    }
    /* A modifier alone can be reported without a regular key. */
    if (prev_mods != mods) ++in->mod_changes;
    in->modifiers = mods;
    for (unsigned i = 0; i < 8; ++i)
        in->keys[KEY_CTRL + i] = !!(in->modifiers & (1u << i));
    return 1;
}

#ifndef KM_VSH
static void poll_keyboard(Inputs *in, int capture) {
    KbInfo info = {0};
    int port = !ioKbGetInfo(&info) && !(info.info & 1) ? first_port(info.status) : -1;
    if (in->kb_port != port) {
        in->kb_port = port;
        release_keys(in);
        in->esc_armed = in->kb_mode_ok = 0;
        in->kb_packets = in->mod_changes = 0;
        in->char_mode = in->char_unavailable = 0;
        in->last_modifiers = 0;
        strcpy(in->last_key, "NONE");
        if (port >= 0) {
            int raw = ioKbSetCodeType(port, KB_CODETYPE_RAW);
            int packet = ioKbSetReadMode(port, KB_RMODE_PACKET);
            in->kb_mode_ok = (raw == 0 && packet == 0);
            log_event("Keyboard port %d raw=0x%08X packet=0x%08X",
                      port, (unsigned)raw, (unsigned)packet);
        }
    }
    if (port < 0 || !in->kb_mode_ok) return;
    /* For one binding use the RAW event stream, after the activation
       key has been released. Some keyboards only update packet mkey on
       a second key's release. Never use character mode for held axes. */
    if (capture && !in->char_mode && !in->char_unavailable) {
        int rc = ioKbSetReadMode(port, KB_RMODE_INPUTCHAR);
        in->char_mode = !rc;
        in->char_unavailable = !!rc;
        if (rc) log_event("Keyboard capture mode unavailable rc=%08X", (unsigned)rc);
    } else if (!capture && in->char_mode) {
        int rc = ioKbSetReadMode(port, KB_RMODE_PACKET);
        in->char_mode = 0;
        release_keys(in);
        if (rc) {
            /* Drop every held action and reconfigure on the next frame. */
            log_event("Keyboard packet restore failed rc=%08X", (unsigned)rc);
            in->kb_port = -1;
            in->kb_mode_ok = 0;
            return;
        }
    }
    if (in->char_mode) release_keys(in);
    if (!keyboard_report(in, port)) return;
    if (in->modifiers) in->last_modifiers = in->modifiers;
    if (!in->keys[KB_RAWKEY_ESCAPE]) in->esc_armed = 1;
    if (!in->esc_armed) in->keys[KB_RAWKEY_ESCAPE] = 0;
}

static void poll_mouse(Inputs *in) {
    mouseInfo info = {0};
    int port = !ioMouseGetInfo(&info) && !(info.info & 1) ? first_port(info.status) : -1;
    in->dx = in->dy = in->wheel = 0;
    if (in->mouse_port != port) {
        in->mouse_port = port;
        in->buttons = 0;
        in->mouse_packets = 0;
        in->total_x = in->total_y = in->total_wheel = 0;
    }
    if (port < 0) return;
    mouseData data = {0};
    if (ioMouseGetData(port, &data)) {
        in->buttons = 0;
        return;
    }
    if (!data.update) return;
    ++in->mouse_packets;
    in->buttons = data.buttons;
    in->dx = data.x_axis;
    in->dy = data.y_axis;
    in->wheel = data.wheel;
    in->total_x += in->dx;
    in->total_y += in->dy;
    in->total_wheel += in->wheel;
}

/* Only a physical pad may navigate menus. Never treat our own LDD
   output as new input, even if the virtual port is the first one. */
static void poll_controller(Inputs *in, int virtual_port) {
    padInfo2 info = {0};
    int port = -1;
    in->connected_pads = in->virtual_pads = 0;
    in->ports_valid = !ioPadGetInfo2(&info) && !(info.info & 1);
    if (in->ports_valid) {
        for (int i = 0; i < MAX_PORT_NUM; ++i) {
            if (!(info.port_status[i] & 1)) continue;
            in->connected_pads |= 1u << i;
            if (info.device_type[i] == PAD_TYPE_LDD || i == virtual_port)
                in->virtual_pads |= 1u << i;
            else if (port < 0 && info.device_type[i] == PAD_TYPE_STANDARD) port = i;
        }
    }
    if (in->pad_port != port) {
        in->pad_buttons = 0;
        in->pad_port = port;
    }
    if (port < 0) return;
    padData data = {0};
    if (ioPadGetData(port, &data) || data.len < 0) in->pad_buttons = 0;
    else if (data.len >= 4) in->pad_buttons = (data.button[2] & 255) | ((data.button[3] & 255) << 8);
}

void inputs_poll(Inputs *in, int virtual_port, int capture) {
    if (!in->pad_init) poll_controller(in, virtual_port);
    if (!in->kb_init) poll_keyboard(in, capture);
    if (!in->mouse_init) poll_mouse(in);
}

void inputs_end(const Inputs *in) {
    if (!in->pad_init) ioPadEnd();
    if (!in->mouse_init) ioMouseEnd();
    if (!in->kb_init) {
        if (in->kb_port >= 0 && in->char_mode) ioKbSetReadMode(in->kb_port, KB_RMODE_PACKET);
        ioKbEnd();
    }
}
#endif
