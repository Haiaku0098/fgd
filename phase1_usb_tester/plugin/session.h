#ifndef KM_SESSION_H
#define KM_SESSION_H
#include "virtual_pad.h"
#include <io/kb.h>

typedef struct {
    uint32_t pid;
    TitleId title;
    Profile profiles[2];
    Inputs input;
    VirtualPad output;
    KbConfig previous;
    int own_kb, own_mouse, own_pad;
    int active, disabled, attempts, paused, driving, release, lock, dedicated;
    int kb_intercept, mouse_intercept, kb_read_error;
    int saw_report, saw_action, ticks;
    int kb_notice, kb_wait, config_wait, kb_device;
    int test, phase;
    int64_t start_us;
    int retry_ticks, retried, port_poll;
} Session;

void game_notice(const char *message);
int game_title(TitleId title);
int session_step(Session *s, uint32_t game_pid);
void session_stop(Session *s);

#endif
