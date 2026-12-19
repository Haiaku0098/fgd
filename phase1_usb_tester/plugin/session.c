#include "session.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <io/mouse.h>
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
    s->input.kb_port = s->input.mouse_port = -1;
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
    if (ioKbGetInfo(&k)) {
        kb = ioKbInit(MAX_PORT_NUM);
        s->own_kb = kb == 0;
    }
    if (ioMouseGetInfo(&m)) {
        mouse = ioMouseInit(MAX_PORT_NUM);
        s->own_mouse = mouse == 0;
    }
    log_event("Input init pad=%08X kb=%08X mouse=%08X", (unsigned)pad, (unsigned)kb, (unsigned)mouse);
    virtual_init(&s->output);
    virtual_open(&s->output, pad);
}

static void announce_pad(Session *s) {
    char text[112];
    if (!strcmp(s->title, "GMPADTEST") && s->output.port > 0)
        snprintf(text, sizeof(text), "KM v" KM_VERSION " | Stik P%d | Kosongkan P1 lalu buka ulang Gamepad Test", s->output.port+1);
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

static void keyboard(Session *s) {
    Inputs *in = &s->input;
    KbInfo info = {0};
    int rc = ioKbGetInfo(&info);
    int intercepted = !rc && (info.info & 1);
    if (!s->ticks || s->ticks == 500)
        log_event("Keyboard status=%08X devices=%u flags=%08X", (unsigned)rc, info.connected, info.info);
    if (intercepted != s->kb_intercept)
        log_event("Keyboard intercepted=%d", intercepted);
    s->kb_intercept = intercepted;
    if (intercepted) {
        /* Respect system focus. Do not read keys until access returns. */
        if (s->kb_wait < 500 && ++s->kb_wait == 500) {
            s->kb_notice = 1;
            game_notice("KM | Keyboard dipakai sistem | Tutup menu PS, lepas tombol");
        }
    } else s->kb_wait = 0;
    int port = rc || intercepted ? -1 : first_port(info.status);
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
    int failed = !keyboard_report(in, port);
    if (failed) s->release = 1;
    if (!failed && s->kb_notice) {
        game_notice("KM | Keyboard siap lagi | Lepas semua tombol");
        s->kb_notice = 0;
    }
    if (failed != s->kb_read_error) log_event("Keyboard read error=%d", failed);
    s->kb_read_error = failed;
    if (!s->saw_report && in->kb_packets) {
        s->saw_report = 1;
        log_event("Keyboard reports available");
    }
}

static void mouse(Session *s) {
    Inputs *in = &s->input;
    mouseInfo info = {0};
    int rc = ioMouseGetInfo(&info);
    s->mouse_intercept = !rc && (info.info & 1) && first_port(info.status) >= 0;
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

static void emit(Session *s) {
    Inputs *in = &s->input;
    Pad pad;
    neutral_pad(&pad);
    int chord = in->keys[KEY_CTRL] && in->keys[KEY_ALT];
    int toggle = chord && in->keys[KB_RAWKEY_F10];
    int mode = in->keys[KB_RAWKEY_F11] &&
               (chord || (!memchr(s->profiles[0].key, KB_RAWKEY_F11, ACTIONS) &&
                          !memchr(s->profiles[1].key, KB_RAWKEY_F11, ACTIONS)));
    if (s->kb_intercept || s->mouse_intercept) s->release = 1;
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
        if (!s->ticks) announce_pad(s);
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
        keyboard(s);
        mouse(s);
        emit(s);
        if (s->ticks < 501) ++s->ticks;
        if (s->ticks == 500 && !s->saw_action && !s->kb_intercept) {
            if (s->input.kb_port < 0 && s->input.mouse_port < 0)
                game_notice("KM | Input USB belum terdeteksi");
            else if (s->input.kb_port >= 0 && !s->input.kb_mode_ok)
                game_notice("KM | Gagal mengatur keyboard");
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
