#include "diagnostics.h"
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>
#include <sysutil/msg.h>

static int dismissed;

void log_event(const char *format, ...) {
    static const char *const paths[] = {
        "/dev_hdd0/tmp/km_phase1.log",
        "/dev_hdd0/game/KMUSB0001/USRDIR/km_phase1.log",
        "/dev_usb000/km_phase1.log",
        "/dev_usb001/km_phase1.log"
    };
    static unsigned unavailable;
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    /* Close each record before the next potentially failing SDK call. */
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        if (unavailable & (1u << i)) continue;
        FILE *file = fopen(paths[i], "a");
        if (file) {
            fprintf(file, "%s\n", line);
            fclose(file);
        } else {
            /* Do not repeatedly open an absent USB mount during startup. */
            unavailable |= (1u << i);
        }
    }
}

static void dismiss_error(msgButton button, void *data) {
    (void)button;
    (void)data;
    dismissed = 1;
}

void show_error(const char *stage, int code) {
    char message[240];
    log_event("ERROR %s (0x%08X)", stage, (unsigned)code);
    /* The system dialog is best effort, even when the framebuffer failed. */
    snprintf(message, sizeof(message),
             "KM USB Tester v" KM_VERSION "\n%s (0x%08X)\n"
             "Check km_phase1.log in /dev_hdd0/tmp or on USB.\n"
             "Press OK to return to XMB.", stage, (unsigned)code);
    dismissed = 0;
    int rc = msgDialogOpen2(MSG_DIALOG_NORMAL | MSG_DIALOG_BTN_TYPE_OK,
                            message, dismiss_error, NULL, NULL);
    log_event("msgDialogOpen2=0x%08X", (unsigned)rc);
    if (rc != 0) return;
    for (int i = 0; i < 1500 && !dismissed && check_running(); ++i)
        usleep(10000);
    if (!dismissed) msgDialogAbort();
}
