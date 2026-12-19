#include "session.h"
#include "hid.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <io/mouse.h>
#include <lv2/systime.h>
#include <stdio.h>
#include <string.h>

/* The XMB owns its input libraries. End only libraries we started and
   restore the keyboard mode we temporarily borrowed for this game. */
static void restore_keyboard(Session *s) {
    Inputs *in = &s->input;
    if (in->kb_port >= 0 && in->kb_mode_ok) {
        ioKbSetCodeType(in->kb_port, s->previous.codetype);
        ioKbSetReadMode(in->kb_port, s->previous.rmode);
    }
    in->kb_port = -1;
    in->kb_mode_ok = 0;
    memset(in->keys, 0, sizeof(in->keys));
    in->modifiers = 0;
}

void session_stop(Session *s) {
    if (s->active) {
        virtual_close(&s->output);
        if (s->hid_test) hid_end();
        restore_keyboard(s);
        if (s->own_mouse) ioMouseEnd();
        if (s->own_kb) ioKbEnd();
        if (s->own_pad) ioPadEnd();
        log_event("Session stopped");
    }
    memset(s, 0, sizeof(*s));
}

static void open_game(Session *s) {
    remember_title(s->title);
    int foot = load_profile(&s->profiles[0], s->title, 0);
    s->dedicated = foot == 1;
    int car = load_profile(&s->profiles[1], s->title, 1);
    log_event("Session %s profile=%d car=%d", s->title, foot, car);
    s->input.kb_port = s->input.mouse_port = s->kb_device = -1;
    /* Consume the opt-in on the next game even if it isn't the tester. */
    uint8_t armed = 0, clear = 0;
    int read_mode = km_read(KM_TEST_FILE, &armed, 1);
    if (read_mode == 1 && (armed == KM_TEST_ARMED || armed == KM_USB_ARMED || armed == KM_HID_ARMED)) {
        if (km_write(KM_TEST_FILE, &clear, 1)) {
            s->test = armed == KM_TEST_ARMED && !strcmp(s->title, KM_TEST_ID);
            s->hid_test = armed == KM_HID_ARMED && !strcmp(s->title, KM_TEST_ID);
            s->usb_mode = armed == KM_USB_ARMED ? USB_MANUAL : USB_OFF;
        }
    }
    log_event("Launch read=%d mode=%02X analog=%d USB=%d",
              read_mode, (unsigned)armed, s->test, s->usb_mode);
    s->active = 1;
    s->release = 1;
    padInfo2 p = {0};
    KbInfo k = {0};
    mouseInfo m = {0};
    int pad = 0, kb = 0, mouse = 0;
    if (ioPadGetInfo2(&p)) {
        pad = ioPadInit(MAX_PORT_NUM);
        s->own_pad = pad == 0;
        if (pad && ioPadGetInfo2(&p) == 0) pad = 0;
    }
    if (!s->hid_test && ioKbGetInfo(&k)) {
        kb = ioKbInit(MAX_PORT_NUM);
        s->own_kb = kb == 0;
    }
    if (!s->hid_test && !s->usb_mode && ioMouseGetInfo(&m)) {
        mouse = ioMouseInit(MAX_PORT_NUM);
        s->own_mouse = mouse == 0;
    }
    log_event("Input init pad=%08X kb=%08X mouse=%08X", (unsigned)pad, (unsigned)kb, (unsigned)mouse);
    virtual_init(&s->output);
    virtual_open(&s->output, pad);
}

/* The tester only follows P1. Choose its input at actual port assignment,
   including relaunches, even when another title consumed the F7 request.
   Leave F6 independent and keep the normal focus policy in other games. */
static void announce_pad(Session *s) {
    char text[112];
    if (s->hid_test) {
        if (!s->ticks) {
            s->hid_start = sysGetSystemTime();
            game_notice("KM v" KM_VERSION " GMPADTEST | F8 HID | Tunggu H1");
        }
        return;
    }
    int tester_usb = !s->test && s->output.port == 0 && !strcmp(s->title, KM_TEST_ID);
    if (s->usb_mode == USB_AUTO && !tester_usb) {
        restore_keyboard(s);
        s->usb_mode = USB_OFF;
        s->overlay = s->views = s->views_known = s->initial_views = 0;
        s->release = 1;
    }
    if (tester_usb && s->usb_mode == USB_OFF) {
        s->usb_mode = USB_AUTO;
        s->usb_ready = s->usb_reads = s->usb_packets = s->usb_errors = 0;
        s->usb_start = sysGetSystemTime();
        s->saw_action = s->kb_notice = s->mouse_intercept = 0;
        s->input.buttons = s->input.dx = s->input.dy = 0;
        s->input.mouse_port = -1;
        s->release = 1;
        log_event("GMPADTEST P1 USB AUTO");
    }
    if (!strcmp(s->title, KM_TEST_ID) && s->output.port > 0)
        snprintf(text, sizeof(text), "KM v" KM_VERSION " | Stik P%d | Kosongkan P1 lalu buka ulang Gamepad Test", s->output.port+1);
    else if (s->usb_mode == USB_AUTO)
        snprintf(text, sizeof(text), "KM v" KM_VERSION " GMPADTEST | Stik P1 | USB AUTO | Tekan dan lepas W");
    else if (s->usb_mode && s->output.port >= 0)
        snprintf(text, sizeof(text), "KM v" KM_VERSION " %s | Stik P%d | F7 USB | Tekan dan lepas W", s->title, s->output.port+1);
    else if (s->output.port < 0)
        snprintf(text, sizeof(text), "KM v" KM_VERSION " %s | Port tak terbaca | Coba input", s->title);
    else
        snprintf(text, sizeof(text), "KM v" KM_VERSION " %s | Stik P%d | %s | F11 kendaraan", s->title,
                 s->output.port+1, s->dedicated ? "Profil game" : "Umum");
    game_notice(text);
}

static int first_port(const uint8_t *status) {
    for (int i = 0; i < MAX_PORT_NUM; ++i) if (status[i] == 1) return i;
    return -1;
}

/* Some VSH views remain loaded throughout gameplay. Only for the
   known P1 tester, learn the initial non-OSK set after a stable second
   with the VSH keyboard marked intercepted. A newly loaded view or
   a return of keyboard focus to VSH suspends this exception. Never
   change the system focus or use data outside the returned packet. */
static int usb_overlay(Session *s, int intercepted) {
    int views = game_views();
    int tester = s->output.port == 0 && !strcmp(s->title, KM_TEST_ID);
    int64_t now = sysGetSystemTime();
    if (!s->ticks || views != s->views || intercepted != s->kb_intercept) {
        s->views_since = now;
        s->views = views;
        log_event("USB views=%02X flags=%d tester=%d", (unsigned)views, intercepted, tester);
    }
    if (!tester) return !!(views & ~VIEW_EXPLORE);
    if (views & VIEW_OSK) return 1;
    if (!intercepted) return views != 0;
    if (!s->views_known) {
        if (now - s->views_since < 1000000) return views != 0;
        s->initial_views = views;
        s->views_known = 1;
        log_event("USB initial views=%02X", (unsigned)views);
    }
    /* Once a view disappears it must not be ignored if it comes back. */
    s->initial_views &= views;
    return !!(views & ~s->initial_views);
}

static void keyboard(Session *s) {
    Inputs *in = &s->input;
    KbInfo info = {0};
    int rc = ioKbGetInfo(&info);
    int intercepted = !rc && (info.info & 1);
    int device = rc ? -1 : first_port(info.status);
    if (!s->ticks || s->ticks == 500 || s->kb_device != device || intercepted != s->kb_intercept)
        log_event("Keyboard status=%08X devices=%u flags=%08X port=%d", (unsigned)rc, info.connected, info.info, device);
    s->kb_device = device;
    int overlay = s->usb_mode && usb_overlay(s, intercepted);
    if (s->overlay && !overlay && !s->saw_action) {
        if (s->usb_ready) game_notice("KM | USB lanjut | Lepas tombol lalu coba W");
        s->usb_ready = s->usb_reads = s->usb_packets = s->usb_errors = 0;
        s->usb_start = sysGetSystemTime();
    }
    if (intercepted != s->kb_intercept || overlay != s->overlay) {
        log_event("Keyboard intercepted=%d overlay=%d", intercepted, overlay);
        restore_keyboard(s);
        s->release = 1;
    }
    s->overlay = overlay;
    s->kb_intercept = intercepted;
    if (intercepted && !s->usb_mode) {
        /* Respect system focus. Do not read keys until access returns. */
        if (s->kb_wait < 500 && ++s->kb_wait == 500) {
            s->kb_notice = 1;
            if (!s->test) game_notice(device < 0 ?
                "KM | K0 | Port keyboard tidak terlihat di VSH" :
                "KM v" KM_VERSION " | K1 | Mode biasa | Coba F9 lalu F7 di mapper");
        }
    } else s->kb_wait = 0;
    /* In USB mode let the public read API decide
       whether a packet is available. Never read from a system menu. */
    int port = overlay || (intercepted && !s->usb_mode) ? -1 : device;
    if (port != in->kb_port || (port >= 0 && !in->kb_mode_ok && !s->config_wait)) {
        restore_keyboard(s);
        s->config_wait = 0;
        if (port < 0) return;
        s->release = 1;
        in->kb_port = port;
        s->config_wait = 100;
        int config = ioKbGetConfiguration(port, &s->previous);
        if (config) { log_event("Keyboard config failed %08X", (unsigned)config); return; }
        int raw = ioKbSetCodeType(port, KB_CODETYPE_RAW);
        int packet = ioKbSetReadMode(port, KB_RMODE_PACKET);
        log_event("Keyboard port=%d raw=%08X packet=%08X", port, (unsigned)raw, (unsigned)packet);
        if (raw || packet) {
            ioKbSetCodeType(port, s->previous.codetype);
            ioKbSetReadMode(port, s->previous.rmode);
            return;
        }
        in->kb_mode_ok = 1;
    }
    if (port < 0) return;
    if (!in->kb_mode_ok) {
        if (s->config_wait > 0) --s->config_wait;
        return;
    }
    unsigned packets = in->kb_packets;
    int failed = !keyboard_report(in, port);
    if (s->usb_mode) {
        int fresh = !failed && (packets != in->kb_packets || in->modifiers);
        /* Even if the API succeeds, a filtered, zero-length read must
           never replay a previous direction or action. */
        if (!fresh || packets == in->kb_packets)
            memset(in->keys, 0, 0xe0);
        if (!s->usb_ready) {
            ++s->usb_reads;
            s->usb_errors += failed;
            /* A neutral NO_EVENT packet alone does not prove key delivery. */
            s->usb_packets += fresh && memchr(in->keys, 1, sizeof(in->keys)) != NULL;
        }
    }
    if (failed) s->release = 1;
    if (!failed && s->kb_notice && (packets != in->kb_packets || in->modifiers)) {
        game_notice("KM | Keyboard siap lagi | Lepas semua tombol");
        s->kb_notice = 0;
    }
    if (failed != s->kb_read_error)
        log_event("Keyboard read error=%d rc=%08X", failed, (unsigned)in->kb_result);
    s->kb_read_error = failed;
    if (!s->saw_report && in->kb_packets) {
        s->saw_report = 1;
        log_event("Keyboard reports available");
    }
}

/* Report the result once, giving the player time to try a mapped key.
   Keep listening for hotplug or a delayed first valid report afterwards. */
static void usb_status(Session *s) {
    if (s->usb_ready || (!s->saw_action && sysGetSystemTime() - s->usb_start < 12000000)) return;
    s->usb_ready = 1;
    const char *status = s->saw_action ? "K4 | Input keyboard diterima stik virtual" :
        s->overlay ? "K7 | Input dijeda, cek tampilan sistem" :
        s->kb_device < 0 ? "K0 | Port keyboard tidak terlihat" :
        !s->input.kb_mode_ok || s->kb_read_error || !s->usb_reads ? "K2 | Gagal membaca keyboard" :
        s->usb_packets ? "K6 | Tombol terbaca, belum ada gerakan | Cek profil" :
        "K5 | Belum ada tombol | Coba F8 di menu F9";
    const char *mode = s->usb_mode == USB_AUTO ? "AUTO" : "F7";
    log_event("USB %s reads=%d errors=%d active=%d flags=%d overlay=%d | %s",
              mode, s->usb_reads, s->usb_errors, s->usb_packets, s->kb_intercept, s->overlay, status);
    if (!s->saw_action) {
        char msg[112];
        snprintf(msg, sizeof(msg), "KM | USB %s | %s | V%02X I%d", mode, status,
                 (unsigned)s->views, s->kb_intercept);
        game_notice(msg);
    }
}

static void mouse(Session *s) {
    Inputs *in = &s->input;
    mouseInfo info = {0};
    int rc = ioMouseGetInfo(&info);
    s->mouse_intercept = !rc && (info.info & 1) && first_port(info.status) >= 0;
    if (!s->ticks || s->ticks == 500)
        log_event("Mouse status=%08X devices=%u flags=%08X", (unsigned)rc, info.connected, info.info);
    int port = rc || s->mouse_intercept ? -1 : first_port(info.status);
    in->dx = in->dy = 0;
    if (in->mouse_port != port) {
        in->mouse_port = port;
        in->buttons = 0;
        if (port >= 0) log_event("Mouse port=%d", port);
    }
    if (port < 0) return;
    mouseData data = {0};
    if (ioMouseGetData(port, &data)) { in->buttons = 0; return; }
    if (data.update) {
        in->buttons = data.buttons;
        in->dx = data.x_axis;
        in->dy = data.y_axis;
    }
}

/* A one-time output check requested explicitly from F9. Never use keyboard
   data here. Watch the right stick in Gamepad Test to confirm delivery.
   The API returning success alone does not prove the tester received it. */
static int tester_step(Session *s) {
    if (!s->test) return 0;
    if (s->output.port != 0 || strcmp(s->title, KM_TEST_ID)) {
        log_event("Test cancelled: requires GMPADTEST P1");
        s->test = 0;
        s->release = 1;
        return 0;
    }
    int64_t elapsed = sysGetSystemTime() - s->start_us;
    int phase = elapsed < 3000000 ? 0 : elapsed < 4800000 ? 1 :
                elapsed < 5400000 ? 2 : elapsed < 7200000 ? 3 : 4;
    if (phase && phase != s->phase) {
        TitleId current = {0};
        if (phase != s->phase + 1 || !game_title(current) || strcmp(current, KM_TEST_ID) ||
            ioPadLddGetPortNo(s->output.handle) != 0) {
            log_event("Test cancelled: title, port or timing changed");
            s->test = 0;
            s->release = 1;
            return 0;
        }
        s->phase = phase;
        if (phase == 1) game_notice("KM | Lihat analog kanan | Kanan lalu kiri");
    }
    Pad pad;
    neutral_pad(&pad);
    if (phase == 1) pad.rx = 240;
    if (phase == 3) pad.rx = 16;
    virtual_send(&s->output, &pad);
    s->release = 1;
    if (phase == 4 && !s->output.failed) {
        s->test = 0;
        const char *status = s->kb_device < 0 ? "K0 | Port keyboard tidak terlihat" :
            s->kb_intercept ? "K1 | Keyboard ada, akses VSH ditunda" :
            !s->input.kb_mode_ok || s->kb_read_error ? "K2 | Gagal membaca keyboard" :
            "K3 | Coba tekan dan lepas W";
        char message[112];
        snprintf(message, sizeof(message), "KM | Uji analog selesai | %s", status);
        game_notice(message);
        log_event("Test analog reports accepted | %s", status);
    }
    return 1;
}

static void emit(Session *s) {
    Inputs *in = &s->input;
    Pad pad;
    neutral_pad(&pad);
    int chord = in->keys[KEY_CTRL] && in->keys[KEY_ALT];
    int toggle = chord && in->keys[KB_RAWKEY_F10];
    int mode = in->keys[KB_RAWKEY_F11] &&
               (chord || (!memchr(s->profiles[0].key, KB_RAWKEY_F11, ACTIONS) &&
                          !memchr(s->profiles[1].key, KB_RAWKEY_F11, ACTIONS)));
    if (s->overlay || (s->kb_intercept && !s->usb_mode) || s->mouse_intercept) s->release = 1;
    else if (s->release) {
        if (!in->buttons && !memchr(in->keys, 1, sizeof(in->keys))) s->release = 0;
    } else if (toggle || mode) {
        if (!s->lock) {
            if (toggle) {
                s->paused ^= 1;
                game_notice(s->paused ? "KM dijeda" : "KM aktif");
            } else if (!s->paused) {
                s->driving ^= 1;
                game_notice(s->driving ? "KM | Kendaraan" : "KM | Jalan kaki");
            }
            s->lock = 1;
        }
    } else {
        s->lock = 0;
        if (!s->paused) map_pad(&pad, &s->profiles[s->driving], in);
    }
    virtual_send(&s->output, &pad);
    if (!s->output.failed && !s->saw_action &&
        (memchr(pad.down, 1, sizeof(pad.down)) || pad.rx != 128 || pad.ry != 128 ||
         pad.lx != 128 || pad.ly != 128)) {
        s->saw_action = 1;
        log_event("First mapped report accepted by LDD");
        if (s->usb_mode || !strcmp(s->title, KM_TEST_ID)) game_notice("KM | K4 | Input mapping diterima stik virtual");
    }
}

/* F8 has its own short-lived input path. No keyboard-library polling,
   no mouse, no automatic demo. Leave the physical pad available for exit. */
static void hid_step(Session *s) {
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
        status = hid_begin(now);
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
    case HID_WAIT: game_notice("KM | H1 | Stik P1 | Pasang keyboard sekarang, tunggu H2"); break;
    case HID_READY: game_notice("KM | H2 | Keyboard HID siap | Coba W A S D"); break;
    case HID_MOVED: game_notice("KM | H3 | Arah diterima stik | Lihat analog kiri"); break;
    case HID_NONE: game_notice("KM | H4 | PS3 belum memberi driver akses ke keyboard HID"); break;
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

/* The worker obtains only the active game ID from the VSH. No polling on
   XMB, in the editor, in emulators or after a failed registration. */
int session_step(Session *s, uint32_t game_pid) {
    if (s->pid != game_pid) {
        session_stop(s);
        s->pid = game_pid;
    }
    if (!game_pid || s->disabled) return 200;
    if (!s->active) {
        TitleId id = {0};
        if (!game_title(id) || !title_valid(id)) {
            if (!strcmp(id, "KMUSB0001")) s->disabled = 1;
            else if (++s->attempts == 60) {
                log_event("No valid game Title ID");
                game_notice("KM | Title ID tidak terbaca");
                s->disabled = 1;
            }
            return 150;
        }
        /* Require two consecutive equal results while the game loads. */
        if (strcmp(id, s->title)) {
            memcpy(s->title, id, sizeof(id));
            return 100;
        }
        open_game(s);
    }
    if (s->retry_ticks) {
        if (--s->retry_ticks) return 10;
        virtual_open(&s->output, 0);
    }
    if (virtual_ready(&s->output)) {
        if (!s->ticks) {
            announce_pad(s);
            if (s->test) s->start_us = sysGetSystemTime();
            if (s->usb_mode == USB_MANUAL) s->usb_start = sysGetSystemTime();
        }
        /* Observe reassignment through the normal PS menu, without reading
           controller reports intended for the game or claiming a port. */
        if (++s->port_poll == 100) {
            s->port_poll = 0;
            int port = ioPadLddGetPortNo(s->output.handle);
            if (port >= 0 && port < MAX_PORT_NUM && port != s->output.port) {
                log_event("LDD port changed %d -> %d", s->output.port, port);
                s->output.port = port;
                s->release = 1;
                announce_pad(s);
            }
        }
        if (s->hid_test) {
            hid_step(s);
            if (!s->output.failed) {
                s->ticks = 1;
                return s->hid_state >= HID_NONE ? 150 : 10;
            }
        } else {
            keyboard(s);
            if (!s->usb_mode) mouse(s);
            if (!tester_step(s)) emit(s);
            if (s->usb_mode && !s->output.failed) usb_status(s);
            if (s->ticks < 501) ++s->ticks;
            if (!s->test && !s->usb_mode && s->ticks == 500 && !s->saw_action && !s->kb_intercept) {
                if (s->input.kb_port < 0 && s->input.mouse_port < 0)
                    game_notice("KM | Input USB belum terdeteksi");
                else if (s->input.kb_port >= 0 && !s->input.kb_mode_ok)
                    game_notice("KM | Gagal mengatur keyboard");
            }
        }
    }
    if (s->output.failed) {
        /* A rapid relaunch may leave the port unavailable. Only retry after
           our previous handle was successfully released. Never retry forever. */
        if (!s->retried && !s->output.unregister_error &&
            s->output.error == PAD_ERROR_INVALID_PARAMETER && !strcmp(s->output.failed, "port")) {
            s->retried = 1;
            s->retry_ticks = 50;
            s->release = 1;
            log_event("LDD port retry after clean unregister");
            return 10;
        }
        char msg[100];
        snprintf(msg, sizeof(msg), "KM v" KM_VERSION " | LDD %s gagal %08X", s->output.failed, s->output.error);
        game_notice(msg);
        session_stop(s);
        s->pid = game_pid;
        s->disabled = 1;
        return 200;
    }
    return 10;
}
