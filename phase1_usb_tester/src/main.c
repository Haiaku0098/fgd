#include <stddef.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include "diagnostics.h"
#include "app.h"
#include "paint.h"

SYS_PROCESS_PARAM(1001, 0x100000);

static int running = 1;
static int menu_open, drawing;

static void on_event(uint64_t status, uint64_t param, void *data) {
    (void)param;
    (void)data;
    if (status == SYSUTIL_EXIT_GAME) running = 0;
    if (status == SYSUTIL_MENU_OPEN) menu_open = 1;
    if (status == SYSUTIL_MENU_CLOSE) menu_open = 0;
    if (status == SYSUTIL_DRAW_BEGIN) drawing = 1;
    if (status == SYSUTIL_DRAW_END) drawing = 0;
}

int check_running(void) {
    sysUtilCheckCallback();
    return running;
}

int main(void) {
    log_event("=== KM Mapper v" KM_VERSION " [1] main ===");
    int cb = sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, on_event, NULL);
    log_event("sysUtilRegisterCallback=0x%08X", (unsigned)cb);
    if (cb) {
        show_error("sysUtilRegisterCallback", cb);
        return 1;
    }
    int result = 0;
    int io_started = 0;
    Inputs inputs;
    App app;
    VideoContext video;
    /* GCM, sysutil and IO are standard linked modules (as in videoTest). */
    int rc = video_init(&video);
    if (rc) goto video_error;

    /* Prove that one complete frame was displayed before calling any USB API. */
    log_event("[5] Drawing first frame at %ux%u", video.width, video.height);
    draw(&video, NULL, NULL);
    log_event("[5] Submitting first frame");
    rc = video_flip(&video);
    if (rc) goto video_error;
    log_event("[5] First flip complete");
    if (!check_running()) goto done;

    inputs_init(&inputs);
    app_init(&app);
    io_started = 1;
    log_event("[7] Input loop");
    unsigned frames = 0;
    while (check_running()) {
        inputs_poll(&inputs, app.output.port, app.screen == CAPTURE && !app.wait_release && !menu_open && !drawing);
        if (app_frame(&app, &inputs, menu_open || drawing)) {
            log_event("Exit requested by ESC");
            break;
        }
        draw(&video, &app, &inputs);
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
    if (io_started) virtual_close(&app.output);
    if (running) {
        result = 1;
        show_error(video.stage, rc);
    }
done:
    paint_free();
    if (!running) log_event("Exit requested by XMB");
    if (io_started) {
        virtual_close(&app.output);
        inputs_end(&inputs);
    }
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    log_event("[9] Exit status %d", result);
    return result;
}
