#include "virtual_pad.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <string.h>

void virtual_init(VirtualPad *v) {
    memset(v, 0, sizeof(*v));
    v->handle = v->port = -1;
}

static padData packet(const Pad *pad) {
    /* Use the documented button array, never native C bitfield order.
       Standard eight-word report, no pressure or motion extensions. */
    const uint8_t *d = pad->down;
    padData data = {0};
    data.len = 8;
    data.button[1] = 0x74;
    data.button[PAD_BUTTON_OFFSET_DIGITAL1] =
        d[DP_LEFT] * PAD_CTRL_LEFT | d[DP_RIGHT] * PAD_CTRL_RIGHT |
        d[DP_UP] * PAD_CTRL_UP | d[DP_DOWN] * PAD_CTRL_DOWN |
        d[START] * PAD_CTRL_START | d[SELECT] * PAD_CTRL_SELECT |
        d[L3] * PAD_CTRL_L3 | d[R3] * PAD_CTRL_R3;
    data.button[PAD_BUTTON_OFFSET_DIGITAL2] =
        d[CROSS] * PAD_CTRL_CROSS | d[CIRCLE] * PAD_CTRL_CIRCLE |
        d[SQUARE] * PAD_CTRL_SQUARE | d[TRIANGLE] * PAD_CTRL_TRIANGLE |
        d[L1] * PAD_CTRL_L1 | d[R1] * PAD_CTRL_R1 |
        d[L2] * PAD_CTRL_L2 | d[R2] * PAD_CTRL_R2;
    data.button[PAD_BUTTON_OFFSET_ANALOG_RIGHT_X] = pad->rx;
    data.button[PAD_BUTTON_OFFSET_ANALOG_RIGHT_Y] = pad->ry;
    data.button[PAD_BUTTON_OFFSET_ANALOG_LEFT_X] = pad->lx;
    data.button[PAD_BUTTON_OFFSET_ANALOG_LEFT_Y] = pad->ly;
    return data;
}

void virtual_close(VirtualPad *v) {
    if (v->handle >= 0) {
        Pad empty;
        neutral_pad(&empty);
        padData release = packet(&empty);
        unsigned send = ioPadLddDataInsert(v->handle, &release);
        int rc = ioPadLddUnregisterController(v->handle);
        log_event("LDD release=0x%08X unregister=0x%08X", send, (unsigned)rc);
    }
    virtual_init(v);
}

static void failed(VirtualPad *v, const char *stage, unsigned error) {
    log_event("LDD %s failed 0x%08X", stage, error);
    virtual_close(v);
    v->failed = stage;
    v->error = error;
}

void virtual_open(VirtualPad *v, int init_error) {
    if (v->initialized) return;
    virtual_init(v);
    log_event("LDD requested");
    if (init_error) { failed(v, "init", init_error); return; }
    v->initialized = 1;
    v->handle = ioPadLddRegisterController();
    if (v->handle < 0) { failed(v, "register", v->handle); return; }
    v->port = ioPadLddGetPortNo(v->handle);
    if (v->port < 0 || v->port >= MAX_PORT_NUM) {
        failed(v, "port", v->port);
        return;
    }
    log_event("LDD port=%d", v->port);
}

void virtual_send(VirtualPad *v, const Pad *pad) {
    if (v->port < 0) return;
    padData sent = packet(pad);
    unsigned rc = ioPadLddDataInsert(v->handle, &sent);
    if (rc) { failed(v, "insert", rc); return; }

    /* The XMB worker must never consume a report intended for a game. */
#ifndef KM_VSH
    /* Registration and insertion alone do not prove delivery. Wait for a
       non-neutral report to actually match on the assigned port. */
    padData received = {0};
    int read = ioPadGetData(v->port, &received);
    v->read_error = (unsigned)read;
    if (read || received.len < 8) return;
    int active = sent.button[2] || sent.button[3] || pad->rx != 128 ||
                 pad->ry != 128 || pad->lx != 128 || pad->ly != 128;
    if (!v->verified && active &&
        !memcmp(sent.button + 2, received.button + 2, 6 * sizeof(u16))) {
        v->verified = 1;
        log_event("LDD non-neutral readback OK");
    }
#endif
}
