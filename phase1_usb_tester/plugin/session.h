#ifndef KM_SESSION_H
#define KM_SESSION_H
#include "virtual_pad.h"
#include <io/kb.h>

enum { USB_OFF, USB_MANUAL, USB_AUTO, USB_LIVE };
enum { VIEW_XMB = 1, VIEW_OSK = 2, VIEW_OSKCONF = 4, VIEW_DIALOG = 8, VIEW_EXPLORE = 16 };

typedef struct {
    uint32_t pid;
    TitleId title, pending_title;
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
    int hid_test, hid_state;
    uint32_t hid_usb_id;
    int64_t hid_start;
    int usb_mode, overlay, usb_ready, usb_reads, usb_packets, usb_errors;
    int views, initial_views, views_known;
    int mode_checked;
    int64_t last_report;
    int64_t views_since, usb_start;
    int64_t start_us;
    int retry_ticks, retried, port_poll;
    int switching, recovering, xmb_checked;
} Session;

void game_notice(const char *message);
void remember_notice(const char *message);
void reply_to_launcher(Session *s);
void session_park(Session *s);
void session_wait(Session *s);
int game_title(TitleId title);
int game_views(void);
void hid_step(Session *s);
void portable_begin(Session *s);
void live_begin(Session *s);
int portable_step(Session *s, uint32_t game_pid);
void portable_stop(Session *s);
int session_step(Session *s, uint32_t game_pid);
void session_stop(Session *s);

#endif
