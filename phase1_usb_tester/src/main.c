#include <stdio.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include "diagnostics.h"
#include "font8x8.h"
#include "inputs.h"

SYS_PROCESS_PARAM(1001, 0x100000);

#define BG      0xFF10141D
#define PANEL   0xFF1A2230
#define WHITE   0xFFF0F4F8
#define MUTED   0xFFABBCD1
#define GREEN   0xFF2ECC71
#define RED     0xFFFF867A
#define CYAN    0xFF38BDF8
#define YELLOW  0xFFFACC15

static int running = 1;

static void on_event(uint64_t status, uint64_t param, void *data) {
    (void)param;
    (void)data;
    if (status == SYSUTIL_EXIT_GAME) running = 0;
}

int check_running(void) {
    sysUtilCheckCallback();
    return running;
}

/* Fit a 70-column layout to the active XMB output, including SD. */
typedef struct {
    VideoContext *v;
    int left, top, scale;
} Layout;

static void line(const Layout *l, int y, uint32_t color, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));

static void line(const Layout *l, int y, uint32_t color, const char *fmt, ...) {
    char text[68];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    gfx_draw_string(l->v, l->left + 12*l->scale, l->top + y*l->scale, text, color, l->scale);
}

static void status_line(const Layout *l, int y, int init, int port) {
    if (init) line(l, y, RED, "INIT ERROR   0x%08X", (unsigned)init);
    else if (port < 0) line(l, y, MUTED, "DISCONNECTED   Connect a USB device to start testing");
    else line(l, y, GREEN, "CONNECTED   Port %d", port);
}

static void draw(VideoContext *v, const Inputs *in) {
    int s = (v->width >= 1800 && v->height >= 960) ? 3 :
            (v->width >= 1200 && v->height >= 640) ? 2 : 1;
    int x = ((int)v->width - 560*s)/2;
    int y = ((int)v->height - 288*s)/2;
    Layout l = {v, x, y, s};
    video_clear(v, BG);
    line(&l, 1, CYAN, "PS3   /   KEYBOARD & MOUSE USB TESTER     v" KM_VERSION);
    line(&l, 18, MUTED, "PHASE 1     %u x %u     %s", v->width, v->height,
         in ? "LIVE INPUT" : "STARTING USB...");
    gfx_draw_rect(v, x, y+38*s, 560*s, 96*s, PANEL);
    gfx_draw_rect(v, x, y+144*s, 560*s, 116*s, PANEL);
    line(&l, 49, YELLOW, "KEYBOARD");
    line(&l, 155, YELLOW, "MOUSE");
    line(&l, 275, MUTED, "Exit with ESC or PS Button > Quit Game");
    if (!in) return;

    status_line(&l, 65, in->kb_init, in->kb_port);
    if (in->kb_port >= 0 && !in->kb_mode_ok)
        line(&l, 81, RED, "RAW / PACKET mode failed. Reconnect keyboard.");
    else line(&l, 81, WHITE, "Last key     %s", in->last_key);
    line(&l, 97, WHITE, "L-Ctrl %u    L-Shift %u    L-Alt %u    Mask 0x%02X",
         in->modifiers & 1u, (in->modifiers >> 1) & 1u,
         (in->modifiers >> 2) & 1u, in->modifiers);
    line(&l, 113, MUTED, "Packets      %u", in->kb_packets);

    status_line(&l, 171, in->mouse_init, in->mouse_port);
    line(&l, 187, in->buttons ? CYAN : WHITE, "Left %-8s  Right %-8s  Middle %-8s  0x%02X",
         in->buttons & 1 ? "PRESSED" : "RELEASED",
         in->buttons & 2 ? "PRESSED" : "RELEASED",
         in->buttons & 4 ? "PRESSED" : "RELEASED", in->buttons);
    line(&l, 203, WHITE, "Delta   X %+5d     Y %+5d     Wheel %+4d", in->dx, in->dy, in->wheel);
    line(&l, 219, WHITE, "Total   X %+8lld  Y %+8lld  Wheel %+6lld",
         (long long)in->total_x, (long long)in->total_y, (long long)in->total_wheel);
    line(&l, 235, MUTED, "Packets      %u", in->mouse_packets);
}

int main(void) {
    log_event("=== KM USB Tester v" KM_VERSION " [1] main ===");
    int cb = sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, on_event, NULL);
    log_event("sysUtilRegisterCallback=0x%08X", (unsigned)cb);
    if (cb) {
        show_error("sysUtilRegisterCallback", cb);
        return 1;
    }
    int result = 0;
    int io_started = 0;
    Inputs inputs;
    VideoContext video;
    /* GCM, sysutil and IO are standard linked modules (as in videoTest). */
    int rc = video_init(&video);
    if (rc) goto video_error;

    /* Prove that one complete frame was displayed before calling any USB API. */
    log_event("[5] Drawing first frame at %ux%u", video.width, video.height);
    draw(&video, NULL);
    log_event("[5] Submitting first frame");
    rc = video_flip(&video);
    if (rc) goto video_error;
    log_event("[5] First flip complete");
    if (!check_running()) goto done;

    inputs_init(&inputs);
    io_started = 1;
    log_event("[7] Input loop");
    unsigned frames = 0;
    while (check_running()) {
        if (inputs_poll(&inputs)) {
            log_event("Exit requested by ESC");
            break;
        }
        draw(&video, &inputs);
        rc = video_flip(&video);
        if (rc) goto video_error;
        if (frames < 120) {
            ++frames;
            if (frames == 1) log_event("[8] Live screen displayed");
            if (frames == 120) log_event("[8] 120 live frames OK");
        }
    }
    goto done;

video_error:
    if (running) {
        result = 1;
        show_error(video.stage, rc);
    }
done:
    if (!running) log_event("Exit requested by XMB");
    if (io_started) inputs_end(&inputs);
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    log_event("[9] Exit status %d", result);
    return result;
}
