#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/process.h>
#include <sysmodule/sysmodule.h>
#include <sysutil/sysutil.h>
#include <io/kb.h>
#include <io/mouse.h>

#include "video.h"
#include "font8x8.h"

/* Wajib untuk kernel LV2 PS3: prioritas thread 1001, stack size 1 MB */
SYS_PROCESS_PARAM(1001, 0x100000);

#define MAX_PORTS 7

/* Warna ARGB */
#define COL_BG          0xFF10141D
#define COL_PANEL       0xFF1A2230
#define COL_BORDER      0xFF2E3B52
#define COL_TEXT_WHITE  0xFFF0F4F8
#define COL_TEXT_MUTED  0xFF8A99AD
#define COL_GREEN       0xFF2ECC71
#define COL_RED         0xFFE74C3C
#define COL_CYAN        0xFF38BDF8
#define COL_YELLOW      0xFFFACC15

static volatile int g_running = 1;

static void write_debug_log(const char *msg) {
    FILE *f = fopen("/dev_hdd0/tmp/km_phase1.log", "a");
    if (f) {
        fprintf(f, "%s\n", msg);
        fflush(f);
        fclose(f);
    }
    FILE *f_usb = fopen("/dev_usb000/km_phase1.log", "a");
    if (f_usb) {
        fprintf(f_usb, "%s\n", msg);
        fflush(f_usb);
        fclose(f_usb);
    }
}

static void sysutil_exit_callback(uint64_t status, uint64_t param, void *userdata) {
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME) {
        g_running = 0;
    }
}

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

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;

    remove("/dev_hdd0/tmp/km_phase1.log");
    remove("/dev_usb000/km_phase1.log");
    write_debug_log("[1] main() started");

    sysUtilRegisterCallback(0, sysutil_exit_callback, NULL);
    write_debug_log("[2] sysUtilRegisterCallback OK");

    int gcm_ret = sysModuleLoad(SYSMODULE_GCM_SYS);
    int mod_ret = sysModuleLoad(SYSMODULE_IO);
    char log_buf[128];
    snprintf(log_buf, sizeof(log_buf), "[3] GCM_SYS=%d, IO=%d", gcm_ret, mod_ret);
    write_debug_log(log_buf);

    VideoContext vctx;
    int vid_ret = video_init(&vctx);
    snprintf(log_buf, sizeof(log_buf), "[4] video_init() = %d (res: %ux%u)", vid_ret, vctx.width, vctx.height);
    write_debug_log(log_buf);

    if (vid_ret != 0) {
        if (mod_ret == 0) sysModuleUnload(SYSMODULE_IO);
        sysProcessExit(1);
    }

    int kb_init_ret    = ioKbInit(MAX_PORTS);
    int mouse_init_ret = ioMouseInit(MAX_PORTS);
    snprintf(log_buf, sizeof(log_buf), "[5] ioKbInit=%d, ioMouseInit=%d", kb_init_ret, mouse_init_ret);
    write_debug_log(log_buf);

    if (kb_init_ret == 0) {
        for (uint32_t p = 0; p < MAX_PORTS; p++) {
            ioKbSetCodeType(p, KB_CODETYPE_RAW);
            ioKbSetReadMode(p, KB_RMODE_PACKET);
        }
    }

    int kb_connected = 0;
    int kb_active_port = -1;
    char last_key_str[64] = "NONE";
    KbMkey last_mkey;
    memset(&last_mkey, 0, sizeof(KbMkey));
    uint32_t kb_packet_count = 0;

    int mouse_connected = 0;
    int mouse_active_port = -1;
    int8_t last_dx = 0;
    int8_t last_dy = 0;
    int8_t last_wheel = 0;
    int32_t total_x = 0;
    int32_t total_y = 0;
    int32_t total_wheel = 0;
    uint8_t mouse_buttons = 0;
    uint32_t mouse_packet_count = 0;

    char line_buf[128];
    write_debug_log("[6] Entering main loop");

    while (g_running) {
        sysUtilCheckCallback();

        kb_connected = 0;
        kb_active_port = -1;
        if (kb_init_ret == 0) {
            KbInfo kb_info;
            memset(&kb_info, 0, sizeof(KbInfo));
            if (ioKbGetInfo(&kb_info) == 0) {
                for (uint32_t p = 0; p < MAX_PORTS; p++) {
                    if (kb_info.status[p] != 0) {
                        kb_connected = 1;
                        if (kb_active_port == -1) kb_active_port = (int)p;

                        KbData kb_data;
                        memset(&kb_data, 0, sizeof(KbData));
                        if (ioKbRead(p, &kb_data) == 0) {
                            last_mkey = kb_data.mkey;
                            if (kb_data.nb_keycode > 0) {
                                kb_packet_count++;
                                uint16_t k = kb_data.keycode[kb_data.nb_keycode - 1];
                                if (k != 0x0000 && k != 0x0001) {
                                    decode_hid_key(k, last_key_str, sizeof(last_key_str));
                                    if ((k & 0xFF) == 0x29) {
                                        g_running = 0;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        mouse_connected = 0;
        mouse_active_port = -1;
        last_dx = 0;
        last_dy = 0;
        last_wheel = 0;

        if (mouse_init_ret == 0) {
            mouseInfo m_info;
            memset(&m_info, 0, sizeof(mouseInfo));
            if (ioMouseGetInfo(&m_info) == 0) {
                for (uint32_t p = 0; p < MAX_PORTS; p++) {
                    if (m_info.status[p] != 0) {
                        mouse_connected = 1;
                        if (mouse_active_port == -1) mouse_active_port = (int)p;

                        mouseData m_data;
                        memset(&m_data, 0, sizeof(mouseData));
                        if (ioMouseGetData(p, &m_data) == 0 && m_data.update != 0) {
                            mouse_packet_count++;
                            mouse_buttons = m_data.buttons;
                            last_dx       = m_data.x_axis;
                            last_dy       = m_data.y_axis;
                            last_wheel    = m_data.wheel;

                            total_x     += m_data.x_axis;
                            total_y     += m_data.y_axis;
                            total_wheel += m_data.wheel;
                        }
                    }
                }
            }
        }

        video_clear(&vctx, COL_BG);

        int margin_x = 60;
        int cur_y = 45;

        gfx_draw_string(&vctx, margin_x, cur_y, "PS3 UNIVERSAL K&M MAPPER - PHASE 1: USB INPUT TESTER", COL_CYAN, 2);
        cur_y += 28;
        snprintf(line_buf, sizeof(line_buf), "SYSMODULE_IO: %d | ioKbInit: %d | ioMouseInit: %d | Res: %ux%u",
                 mod_ret, kb_init_ret, mouse_init_ret, vctx.width, vctx.height);
        gfx_draw_string(&vctx, margin_x, cur_y, line_buf, COL_TEXT_MUTED, 2);
        cur_y += 38;

        gfx_draw_rect(&vctx, margin_x, cur_y, vctx.width - (margin_x * 2), 185, COL_PANEL);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 15, "[ USB KEYBOARD STATUS ]", COL_YELLOW, 2);

        if (kb_connected) {
            snprintf(line_buf, sizeof(line_buf), "Connection : CONNECTED (Port %d)", kb_active_port);
            gfx_draw_string(&vctx, margin_x + 20, cur_y + 50, line_buf, COL_GREEN, 2);
        } else {
            gfx_draw_string(&vctx, margin_x + 20, cur_y + 50, "Connection : DISCONNECTED (Plug USB Keyboard)", COL_RED, 2);
        }

        snprintf(line_buf, sizeof(line_buf), "Last Key   : %s", last_key_str);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 85, line_buf, COL_TEXT_WHITE, 2);

        uint32_t mkey_val = 0;
        size_t copy_sz = sizeof(last_mkey) < sizeof(uint32_t) ? sizeof(last_mkey) : sizeof(uint32_t);
        memcpy(&mkey_val, &last_mkey, copy_sz);
        snprintf(line_buf, sizeof(line_buf), "Modifiers  : L-Ctrl:%d L-Shift:%d L-Alt:%d | RawMask:0x%02X",
                 (mkey_val & 0x01) ? 1 : 0,
                 (mkey_val & 0x02) ? 1 : 0,
                 (mkey_val & 0x04) ? 1 : 0,
                 (uint8_t)(mkey_val & 0xFF));
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 115, line_buf, COL_TEXT_WHITE, 2);

        snprintf(line_buf, sizeof(line_buf), "Packets Rx : %u", kb_packet_count);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 145, line_buf, COL_TEXT_MUTED, 2);

        cur_y += 205;

        gfx_draw_rect(&vctx, margin_x, cur_y, vctx.width - (margin_x * 2), 245, COL_PANEL);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 15, "[ USB MOUSE STATUS ]", COL_YELLOW, 2);

        if (mouse_connected) {
            snprintf(line_buf, sizeof(line_buf), "Connection : CONNECTED (Port %d)", mouse_active_port);
            gfx_draw_string(&vctx, margin_x + 20, cur_y + 50, line_buf, COL_GREEN, 2);
        } else {
            gfx_draw_string(&vctx, margin_x + 20, cur_y + 50, "Connection : DISCONNECTED (Plug USB Mouse)", COL_RED, 2);
        }

        int lmb = (mouse_buttons & 0x01) ? 1 : 0;
        int rmb = (mouse_buttons & 0x02) ? 1 : 0;
        int mmb = (mouse_buttons & 0x04) ? 1 : 0;

        snprintf(line_buf, sizeof(line_buf), "Buttons    : LMB: %s | RMB: %s | MMB: %s (Mask: 0x%02X)",
                 lmb ? "PRESSED " : "RELEASED",
                 rmb ? "PRESSED " : "RELEASED",
                 mmb ? "PRESSED " : "RELEASED",
                 mouse_buttons);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 85, line_buf, (lmb || rmb || mmb) ? COL_CYAN : COL_TEXT_WHITE, 2);

        snprintf(line_buf, sizeof(line_buf), "Delta Move : Mouse X: %+4d | Mouse Y: %+4d | Wheel: %+3d",
                 last_dx, last_dy, last_wheel);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 120, line_buf, COL_TEXT_WHITE, 2);

        snprintf(line_buf, sizeof(line_buf), "Accumulated: Total X: %+6d | Total Y: %+6d | Wheel: %+4d",
                 total_x, total_y, total_wheel);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 155, line_buf, COL_TEXT_WHITE, 2);

        snprintf(line_buf, sizeof(line_buf), "Packets Rx : %u", mouse_packet_count);
        gfx_draw_string(&vctx, margin_x + 20, cur_y + 190, line_buf, COL_TEXT_MUTED, 2);

        cur_y += 265;

        gfx_draw_string(&vctx, margin_x, cur_y, "Press [ESC] on USB Keyboard or [PS Button -> Quit] to exit to XMB.", COL_TEXT_MUTED, 2);

        video_flip(&vctx);
    }

    write_debug_log("[7] Exiting cleanly");
    if (mouse_init_ret == 0) ioMouseEnd();
    if (kb_init_ret == 0)    ioKbEnd();
    if (mod_ret == 0)        sysModuleUnload(SYSMODULE_IO);

    sysProcessExit(0);
    return 0;
}
