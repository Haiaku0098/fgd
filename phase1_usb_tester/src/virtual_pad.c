#include "virtual_pad.h"
#include "diagnostics.h"
#include <io/pad.h>
#include <lv2/systime.h>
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
    /* LDD PS bit is in word zero, separate from Select/Start and game buttons. */
    data.button[0] = d[PS_BUTTON] ? 1u : 0u;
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
    int rc = 0;
    if (v->handle >= 0) {
        Pad empty;
        neutral_pad(&empty);
        padData release = packet(&empty);
        if (v->ready) {
            unsigned send = ioPadLddDataInsert(v->handle, &release);
            log_event("LDD release=0x%08X", send);
        }
        rc = ioPadLddUnregisterController(v->handle);
        log_event("LDD unregister=0x%08X", (unsigned)rc);
    }
    virtual_init(v);
    v->unregister_error = rc;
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
    log_event("LDD registered handle=%d", v->handle);
}

/* GetPortNo can fail just after registration. Keep one handle and poll
   from the existing loop so quitting or changing title still cancels it. */
int virtual_ready(VirtualPad *v) {
    if (!v->initialized || v->ready) return v->ready;
    int64_t now = sysGetSystemTime();
    if (v->probes && now < v->next_probe) return 0;
    int port = ioPadLddGetPortNo(v->handle);
    ++v->probes;
    if (port >= 0 && port < MAX_PORT_NUM) {
        v->port = port;
        v->ready = 1;
        log_event("LDD port=%d attempts=%u", port, v->probes);
        return 1;
    }
    unsigned rc = (unsigned)port;
    /* INVALID_PARAMETER, NO_DEVICE, PAD_EBUSY and CELL_EBUSY. */
    if (rc == PAD_ERROR_INVALID_PARAMETER || rc == 0x80121107u ||
        rc == 0x8012110au || rc == 0x8001000au) {
        if (v->probes == 1 || v->probes == 6 || v->probes == 21)
            log_event("LDD port attempt=%u rc=0x%08X", v->probes, rc);
        if (v->probes < 21) {
            v->next_probe = now + 100000;
            return 0;
        }
#ifdef KM_VSH
        /* VSH sends by handle and never reads a game's port. If only the
           port lookup fails, require an accepted neutral report before
           allowing output. Do not guess P1 or any physical port. */
        if (rc == PAD_ERROR_INVALID_PARAMETER) {
            Pad empty;
            neutral_pad(&empty);
            padData probe = packet(&empty);
            unsigned result = ioPadLddDataInsert(v->handle, &probe);
            log_event("LDD neutral probe=0x%08X", result);
            if (!result) {
                v->ready = 1;
                return 1;
            }
        }
#endif
    }
    failed(v, "port", rc);
    return 0;
}

void virtual_send(VirtualPad *v, const Pad *pad) {
    if (!v->ready) return;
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
