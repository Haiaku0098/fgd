#include "session.h"
#include "hid.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <io/mouse.h>
#include <lv2/systime.h>
#include <stdio.h>
#include <string.h>

#ifdef KM_LIVE_ONLY
/* The USB module has no launcher and no file I/O. A manual load in
   webMAN starts one session. Stop on F12, on opening the editor, or
   after 90 seconds without a single accepted action. */
void live_begin(Session *s) {
    memset(s, 0, sizeof(*s));
    s->usb_mode = USB_LIVE;
    s->start_us = sysGetSystemTime() + 90000000;
}

static int finish_live(Session *s, const char *reason) {
    session_stop(s);
    s->disabled = 1;
    if (reason) game_notice(reason);
    return 0;
}
#else
/* A webMAN slot alone cannot tell the launcher whether this worker
   actually started. Acknowledge only a fresh request from the mapper.
   There is no periodic disk write and no access to keyboard data here. */
void remember_notice(const char *message) {
    LastResult result = {0};
    snprintf(result, sizeof(result), "%s", message);
    if (!km_write(KM_LAST_FILE, result, sizeof(result))) log_event("Status write failed");
}

void reply_to_launcher(Session *s) {
    uint64_t ping = 0;
    PluginReply previous;
    if (km_read(KM_PING_FILE, &ping, sizeof(ping)) != 1 || !ping) return;
    if (km_read(KM_PONG_FILE, &previous, sizeof(previous)) == 1 &&
        previous.request == ping && previous.major == KM_MAJOR && previous.minor == KM_MINOR) return;
    /* Arm continuous mode in memory only for this launch. Old replies,
       boot entries and one-shot F6/F7/F8 requests cannot arm it. */
    uint8_t request = 0;
    int live = km_read(KM_TEST_FILE, &request, 1) == 1 && request == KM_LIVE_ARMED;
    if (live) {
        /* The launcher uses the shared system clock. Ignore an abandoned
           request (e.g. webMAN unavailable), even if the reply was lost. */
        uint64_t now = (uint64_t)sysGetSystemTime() + 2;
        if (ping > now || now - ping > 15000000) return;
    }
    PluginReply reply = { ping, KM_MAJOR, KM_MINOR };
    if (km_write(KM_PONG_FILE, &reply, sizeof(reply))) {
        s->usb_mode = live ? USB_LIVE : USB_OFF;
        remember_notice(live ? "M1 | Plugin v" KM_VERSION " siap, XMB + game" :
                               "M1 | Plugin v" KM_VERSION " siap, menunggu game");
        log_event("Launcher acknowledged v" KM_VERSION " live=%d", live);
    }
}

#endif

/* The XMB owns its input libraries. End only libraries we started and
   restore the keyboard mode we temporarily borrowed for this session. */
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
#ifndef KM_LIVE_ONLY
        if (s->hid_test) hid_end();
#endif
        restore_keyboard(s);
        if (s->own_mouse) ioMouseEnd();
        if (s->own_kb) ioKbEnd();
        if (s->own_pad) ioPadEnd();
        log_event("Session stopped");
    }
    memset(s, 0, sizeof(*s));
}

/* Temporarily leave the input libraries to the editor or media player.
   Only an explicitly requested live session resumes on the next XMB. */
void session_park(Session *s) {
    int live = s->usb_mode == USB_LIVE;
    session_stop(s);
    if (live) s->usb_mode = USB_LIVE;
}

/* A game may briefly lack a PID while it loads. Keep the controller
   registered and never leave the last action held during that gap. */
void session_wait(Session *s) {
    if (!s->active) return;
    if (s->usb_mode != USB_LIVE) { session_stop(s); return; }
    if (s->output.ready) {
        Pad idle;
        neutral_pad(&idle);
        virtual_send(&s->output, &idle);
    }
    memset(s->input.keys, 0, sizeof(s->input.keys));
    s->input.buttons = s->input.modifiers = 0;
    s->input.dx = s->input.dy = 0;
    s->release = 1;
}

static void profiles(Session *s) {
#ifdef KM_LIVE_ONLY
    s->profiles[0] = defaults;
    s->profiles[1] = driving_defaults;
#else
    if (s->title[0]) remember_title(s->title);
    int foot = load_profile(&s->profiles[0], s->title, 0);
    s->dedicated = s->title[0] && foot == 1;
    int car = load_profile(&s->profiles[1], s->title, 1);
    log_event("Session %s profile=%d car=%d", s->title[0] ? s->title : "XMB", foot, car);
#endif
}

static void open_devices(Session *s) {
    s->input.kb_port = s->input.mouse_port = s->kb_device = -1;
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
    if (!s->hid_test && (!s->usb_mode || s->usb_mode == USB_LIVE) && ioMouseGetInfo(&m)) {
        mouse = ioMouseInit(MAX_PORT_NUM);
        s->own_mouse = mouse == 0;
    }
    log_event("Input init pad=%08X kb=%08X mouse=%08X", (unsigned)pad, (unsigned)kb, (unsigned)mouse);
    virtual_init(&s->output);
    virtual_open(&s->output, pad);
}

#ifndef KM_LIVE_ONLY
static void open_game(Session *s) {
    profiles(s);
    /* Consume the opt-in on the next game even if it isn't the tester. */
    uint8_t armed = 0, clear = 0;
    int read_mode = km_read(KM_TEST_FILE, &armed, 1);
    uint32_t usb_id = 0;
    if (read_mode < 0) {
        uint8_t request[5];
        if (km_read(KM_TEST_FILE, request, sizeof(request)) == 1 &&
            (usb_id = hid_device_id(request)) != 0) {
            armed = KM_HID_ARMED;
            read_mode = 1;
        }
    }
    if (read_mode == 1 && (armed == KM_TEST_ARMED || armed == KM_USB_ARMED || armed == KM_HID_ARMED)) {
        if (km_write(KM_TEST_FILE, &clear, 1)) {
            s->test = armed == KM_TEST_ARMED && !strcmp(s->title, KM_TEST_ID);
            s->hid_test = armed == KM_HID_ARMED && !strcmp(s->title, KM_TEST_ID);
            if (s->hid_test) s->hid_usb_id = usb_id;
            s->usb_mode = armed == KM_USB_ARMED ? USB_MANUAL : USB_OFF;
        }
    }
    log_event("Launch read=%d mode=%02X analog=%d USB=%d",
              read_mode, (unsigned)armed, s->test, s->usb_mode);
    open_devices(s);
}

#endif

/* F9 + Enter keeps a single LDD handle and the keyboard configuration
   through XMB -> game -> XMB. Resolve the new profile before resuming.
   The mapper itself must never receive its own virtual pad as input. */
static int prepare_live(Session *s, uint32_t pid) {
    if (s->pid != pid) {
        session_wait(s);
        s->pid = pid;
        s->switching = 1;
        s->attempts = 0;
        s->pending_title[0] = 0;
        s->disabled = 0;
        s->recovering = 0;
    }
    if (s->disabled) return 200;
    if (s->active && !s->switching) return 0;
    TitleId id = {0};
    if (pid) {
        int known = game_title(id);
        if (known && !strcmp(id, "KMUSB0001")) {
#ifdef KM_LIVE_ONLY
            s->disabled = 1;
#else
            if (s->active) session_park(s);
            s->pid = pid;
            s->pending_title[0] = 0;
            reply_to_launcher(s);
#endif
            return 400;
        }
        if (!known || !title_valid(id)) {
            s->pending_title[0] = 0;
            if (++s->attempts == 60) {
#ifdef KM_LIVE_ONLY
                s->disabled = 1;
#else
                game_notice("KM | Menunggu Title ID game");
#endif
            }
            return 100;
        }
        if (strcmp(id, s->pending_title)) {
            memcpy(s->pending_title, id, sizeof(id));
            return 50;
        }
    }
    memcpy(s->title, id, sizeof(id));
    profiles(s);
    if (!s->active) open_devices(s);
    s->switching = s->ticks = s->port_poll = 0;
    s->driving = s->lock = s->saw_action = s->saw_report = 0;
    s->usb_ready = s->usb_reads = s->usb_packets = s->usb_errors = 0;
    s->mode_checked = 0;
    s->input.kb_packets = 0;
    s->release = 1;
    s->usb_start = sysGetSystemTime();
    return 0;
}

/* The tester only follows P1. Choose its input at actual port assignment,
   including relaunches, even when another title consumed the F7 request.
   Live sessions and explicit F6/F8 diagnostics keep their own policy. */
static void announce_pad(Session *s) {
    char text[112];
    if (s->usb_mode == USB_LIVE) {
        const char *place = s->pid ? s->title : "X1 | XMB";
        const char *hint = s->paused ? "Dijeda" :
            !strcmp(s->title, KM_TEST_ID) && s->output.port > 0 ? "Kosongkan P1" :
#ifdef KM_LIVE_ONLY
            "USB | F12 stop";
#else
            s->dedicated ? "Profil game" : "Umum";
#endif
        if (s->output.port >= 0)
            snprintf(text, sizeof(text), "KM v" KM_VERSION " | %s | Stik P%d | %s",
                     place, s->output.port + 1, hint);
        else snprintf(text, sizeof(text), "KM v" KM_VERSION " | %s | Port tak terbaca", place);
        game_notice(text);
        return;
    }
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
    int live = s->usb_mode == USB_LIVE;
    int focus_changed = intercepted != s->kb_intercept;
    /* Menu PS, explore and dialog views do not imply an input ban.
       Only yield to text entry. Do not change system focus or read any
       device data other than what the ordinary input APIs deliver. */
    int overlay;
    if (live) {
        s->views = game_views();
        overlay = !!(s->views & (VIEW_OSK | VIEW_OSKCONF));
    } else overlay = s->usb_mode && usb_overlay(s, intercepted);
    if (s->overlay && !overlay && !s->saw_action) {
        if (s->usb_ready) game_notice("KM | USB lanjut | Lepas tombol lalu coba W");
        s->usb_ready = s->usb_reads = s->usb_packets = s->usb_errors = 0;
        s->usb_start = sysGetSystemTime();
    }
    if (focus_changed || overlay != s->overlay) {
        log_event("Keyboard intercepted=%d overlay=%d", intercepted, overlay);
        if (!live || overlay != s->overlay) {
            restore_keyboard(s);
            s->release = 1;
        }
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
    /* USB modes rely on the public read API. Text entry is excluded. */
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
    /* Check once after launch, preserving the original restore snapshot.
       A foreground transition may have reset the port configuration. */
    if (live && s->pid && !s->mode_checked && !s->saw_action && !s->usb_packets &&
        sysGetSystemTime() - s->usb_start >= 3000000) {
        s->mode_checked = 1;
        KbConfig cfg = {0};
        int result = ioKbGetConfiguration(port, &cfg);
        log_event("Game keyboard check rc=%08X type=%d mode=%d", (unsigned)result,
                  cfg.codetype, cfg.rmode);
        if (!result && (cfg.codetype != KB_CODETYPE_RAW || cfg.rmode != KB_RMODE_PACKET)) {
            int raw = ioKbSetCodeType(port, KB_CODETYPE_RAW);
            int packet = ioKbSetReadMode(port, KB_RMODE_PACKET);
            log_event("Game keyboard reset raw=%08X packet=%08X", (unsigned)raw, (unsigned)packet);
            if (raw || packet) {
                restore_keyboard(s);
                s->release = 1;
                return;
            }
        }
    }
    unsigned packets = in->kb_packets;
    int failed = !keyboard_report(in, port);
    if (s->usb_mode) {
        int fresh = !failed && (packets != in->kb_packets || in->modifiers);
        /* A zero-length, unfiltered PACKET read normally means no
           change. Never carry a held key across filtered or changing
           focus when the API stops returning packets. Keep fresh mkey. */
        /* Bound stale XMB navigation without timing out held game axes. */
        int expired = 0;
        if (live && !s->pid) {
            int64_t now = sysGetSystemTime();
            if (packets != in->kb_packets) s->last_report = now;
            else expired = now - s->last_report >= 350000;
        }
        if ((!live || intercepted || focus_changed || expired) && packets == in->kb_packets)
            memset(in->keys, 0, KEY_CTRL);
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
        s->usb_mode == USB_LIVE ? "K5 | Belum ada data tombol | Coba W lagi" :
        "K5 | Belum ada tombol | Coba F8 di menu F9";
    const char *mode = s->usb_mode == USB_LIVE ? (s->pid ? "XMB+GAME" : "XMB") :
                       s->usb_mode == USB_AUTO ? "AUTO" : "F7";
    log_event("USB %s reads=%d errors=%d active=%d flags=%d overlay=%d | %s",
              mode, s->usb_reads, s->usb_errors, s->usb_packets, s->kb_intercept, s->overlay, status);
    if (!s->saw_action) {
        char msg[112];
        snprintf(msg, sizeof(msg), "KM | USB %s | %s | V%02X I%d", mode, status,
                 (unsigned)s->views, s->kb_intercept);
        /* Do not nag on every return to XMB. Diagnose the first
           unsuccessful XMB activation, then keep watching for input. */
        if (s->pid || !s->xmb_checked) game_notice(msg);
    }
    if (!s->pid) s->xmb_checked = 1;
}

static void mouse(Session *s) {
    Inputs *in = &s->input;
    mouseInfo info = {0};
    int rc = ioMouseGetInfo(&info);
    s->mouse_intercept = !rc && (info.info & 1) && first_port(info.status) >= 0;
    if (!s->ticks || s->ticks == 500)
        log_event("Mouse status=%08X devices=%u flags=%08X", (unsigned)rc, info.connected, info.info);
    int live = s->usb_mode == USB_LIVE;
    int port = rc || s->overlay || (!live && s->mouse_intercept) ? -1 : first_port(info.status);
    in->dx = in->dy = 0;
    if (in->mouse_port != port) {
        in->mouse_port = port;
        in->buttons = 0;
        if (port >= 0) log_event("Mouse port=%d", port);
    }
    if (port < 0) return;
    mouseData data = {0};
    if (ioMouseGetData(port, &data)) { in->buttons = 0; return; }
    if (live && s->mouse_intercept && !data.update) in->buttons = 0;
    if (data.update) {
        in->buttons = data.buttons;
        in->dx = data.x_axis;
        in->dy = data.y_axis;
    }
}

#ifndef KM_LIVE_ONLY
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

#endif

static void emit(Session *s) {
    Inputs *in = &s->input;
    Pad pad;
    neutral_pad(&pad);
#ifdef KM_LIVE_ONLY
    /* Both sides work in the fixed USB preset. The full editor keeps
       left/right bindings independent. keyboard_report replaces all
       eight modifiers on every read. */
    in->keys[KEY_CTRL]  |= in->keys[KEY_RCTRL];
    in->keys[KEY_SHIFT] |= in->keys[KEY_RSHIFT];
    in->keys[KEY_ALT]   |= in->keys[KEY_RALT];
#endif
    int chord = in->keys[KEY_CTRL] && in->keys[KEY_ALT];
    int toggle = chord && in->keys[KB_RAWKEY_F10];
    int mode = in->keys[KB_RAWKEY_F11] &&
               (chord || (!memchr(s->profiles[0].key, KB_RAWKEY_F11, ACTIONS) &&
                          !memchr(s->profiles[1].key, KB_RAWKEY_F11, ACTIONS)));
    int live = s->usb_mode == USB_LIVE;
    if (s->overlay || (s->kb_intercept && !s->usb_mode) || (!live && s->mouse_intercept)) s->release = 1;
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
        /* XMB navigation uses digital directions. Use the user's left
           stick keys without sending two navigation events per press. */
        if (live && !s->pid) {
            if (!pad.down[DP_UP] && !pad.down[DP_DOWN]) {
                pad.down[DP_UP] = pad.down[LS_UP] && !pad.down[LS_DOWN];
                pad.down[DP_DOWN] = pad.down[LS_DOWN] && !pad.down[LS_UP];
            }
            if (!pad.down[DP_LEFT] && !pad.down[DP_RIGHT]) {
                pad.down[DP_LEFT] = pad.down[LS_LEFT] && !pad.down[LS_RIGHT];
                pad.down[DP_RIGHT] = pad.down[LS_RIGHT] && !pad.down[LS_LEFT];
            }
            if (pad.down[LS_UP] || pad.down[LS_DOWN]) pad.ly = 128;
            if (pad.down[LS_LEFT] || pad.down[LS_RIGHT]) pad.lx = 128;
        }
    }
    virtual_send(&s->output, &pad);
    if (!s->output.failed && !s->saw_action &&
        (memchr(pad.down, 1, sizeof(pad.down)) || pad.rx != 128 || pad.ry != 128 ||
         pad.lx != 128 || pad.ly != 128)) {
        s->saw_action = 1;
#ifdef KM_LIVE_ONLY
        s->start_us = 0;
#endif
        log_event("First mapped report accepted by LDD");
        if (live && !s->pid) game_notice("KM | X2 | Input XMB dikirim ke stik virtual");
        else if (s->usb_mode || !strcmp(s->title, KM_TEST_ID)) game_notice("KM | K4 | Input mapping diterima stik virtual");
    }
}

#ifndef KM_LIVE_ONLY
/* Without a live request the existing game-only and one-shot modes
   remain inactive on XMB. Only a confirmed XMB is passed here as PID 0. */
static int prepare_game(Session *s, uint32_t game_pid) {
    if (s->pid != game_pid) {
        session_stop(s);
        s->pid = game_pid;
    }
    if (!game_pid || s->disabled) return 200;
    if (!s->active) {
        TitleId id = {0};
        int known = game_title(id);
        if (known && !strcmp(id, "KMUSB0001")) {
            /* The editor can reopen F9 repeatedly. Do not permanently
               disable this PID or consume its one-shot game request. */
            reply_to_launcher(s);
            s->attempts = 0;
            s->title[0] = 0;
            return 400;
        }
        if (!known || !title_valid(id)) {
            if (++s->attempts == 60) {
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
    return 0;
}

#endif

int session_step(Session *s, uint32_t game_pid) {
#ifdef KM_LIVE_ONLY
    if (s->disabled || s->usb_mode != USB_LIVE) return 0;
    if (s->start_us && sysGetSystemTime() >= s->start_us)
        return finish_live(s, "KM USB | Tidak ada aksi selama 90 detik | Selesai");
    int wait = prepare_live(s, game_pid);
    if (s->disabled) return finish_live(s, "KM USB | Editor atau ID tidak tersedia | Selesai");
#else
    int wait = s->usb_mode == USB_LIVE ? prepare_live(s, game_pid) : prepare_game(s, game_pid);
#endif
    if (wait) return wait;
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
#ifndef KM_LIVE_ONLY
        if (s->hid_test) {
            hid_step(s);
            if (!s->output.failed) {
                s->ticks = 1;
                return s->hid_state >= HID_NONE ? 150 : 10;
            }
        } else
#endif
        {
            keyboard(s);
            if (!s->usb_mode || s->usb_mode == USB_LIVE) mouse(s);
#ifdef KM_LIVE_ONLY
            if (s->input.keys[KB_RAWKEY_F12])
                return finish_live(s, "KM USB | F12 | Mapping berhenti");
            emit(s);
#else
            if (!tester_step(s)) emit(s);
#endif
            if (s->usb_mode && !s->output.failed && (s->usb_mode != USB_LIVE || !s->paused))
                usb_status(s);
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
        /* Some systems discard the port at a title boundary. Recover
           once after a clean release, never allocate a duplicate pad. */
        if (s->usb_mode == USB_LIVE && !s->recovering && !s->output.unregister_error &&
            !strcmp(s->output.failed, "insert")) {
            s->recovering = 1;
            s->retry_ticks = 50;
            s->ticks = 0;
            s->release = 1;
            log_event("Live LDD insert retry");
            return 10;
        }
        char msg[100];
        snprintf(msg, sizeof(msg), "KM v" KM_VERSION " | LDD %s gagal %08X", s->output.failed, s->output.error);
#ifdef KM_LIVE_ONLY
        return finish_live(s, msg);
#else
        game_notice(msg);
        session_park(s);
        s->pid = game_pid;
        s->disabled = 1;
        return 200;
#endif
    }
    return 10;
}
