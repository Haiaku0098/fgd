#include "video.h"
#include "diagnostics.h"
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <sysutil/video.h>

#define MB (1024u * 1024u)
#define POLL_COUNT 2000
#define CANCELLED (-100)
#define TIMED_OUT (-101)

static int configure_output(VideoContext *v) {
    videoState state = {0};
    v->stage = "videoGetState";
    for (int i = 0; i < 200; ++i) {
        int rc = videoGetState(VIDEO_PRIMARY, 0, &state);
        if (rc) return rc;
        if (state.state != VIDEO_STATE_BUSY) break;
        if (!check_running()) return CANCELLED;
        usleep(10000);
    }
    if (state.state == VIDEO_STATE_BUSY) return TIMED_OUT;

    const uint8_t current = state.displayMode.resolution;
    const uint8_t modes[] = {current, VIDEO_RESOLUTION_720, VIDEO_RESOLUTION_480,
                             VIDEO_RESOLUTION_576, VIDEO_RESOLUTION_1080};
    log_event("Display state=%u current=%u aspect=%u",
              state.state, current, state.displayMode.aspect);
    v->stage = "videoGetResolution";
    int last_error = -4;
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i) {
        uint8_t mode = modes[i];
        if (!mode || (i && mode == current)) continue;
        if (i && videoGetResolutionAvailability(VIDEO_PRIMARY, mode, VIDEO_ASPECT_AUTO, 0) <= 0)
            continue;
        videoResolution res = {0};
        int rc = videoGetResolution(mode, &res);
        if (rc || !res.width || !res.height) {
            log_event("videoGetResolution(%u)=0x%08X", mode, (unsigned)rc);
            if (rc) last_error = rc;
            continue;
        }
        videoConfiguration config = {0};
        config.resolution = mode;
        config.format = VIDEO_BUFFER_FORMAT_XRGB;
        config.pitch = res.width * sizeof(uint32_t);
        config.aspect = i ? VIDEO_ASPECT_AUTO : state.displayMode.aspect;
        v->stage = "videoConfigure";
        log_event("videoConfigure mode=%u %ux%u", mode, res.width, res.height);
        rc = videoConfigure(VIDEO_PRIMARY, &config, NULL, 1);
        if (rc) {
            log_event("videoConfigure failed 0x%08X", (unsigned)rc);
            last_error = rc;
            continue;
        }
        v->width = res.width;
        v->height = res.height;
        v->pitch = config.pitch;
        return 0;
    }
    return last_error;
}

int video_init(VideoContext *v) {
    memset(v, 0, sizeof(*v));
    v->stage = "host memory";
    /* gcmInitBodyEx needs aligned host IO memory larger than its command buffer. */
    const uint32_t size = 2 * MB;
    void *host = memalign(MB, size);
    if (!host) return -1;
    v->stage = "rsxInit";
    log_event("[2] rsxInit cmd=1MiB host=2MiB");
    int rc = rsxInit(&v->context, MB, size, host);
    if (rc || !v->context) return rc ? rc : -2;
    /* RSX owns references to host and scanout buffers until process teardown. */
    log_event("[3] RSX ready, reading XMB display mode");
    rc = configure_output(v);
    if (rc) return rc;
    gcmSetFlipMode(GCM_FLIP_VSYNC);

    const uint32_t bytes = v->pitch * v->height;
    for (int i = 0; i < 2; ++i) {
        log_event("[4.%d] register display buffer (%u bytes)", i, bytes);
        v->stage = "rsxMemalign";
        v->buffers[i] = rsxMemalign(128, bytes);
        if (!v->buffers[i]) return -6;
        v->stage = "rsxAddressToOffset";
        rc = rsxAddressToOffset(v->buffers[i], &v->offsets[i]);
        if (rc) return rc;
        v->stage = "gcmSetDisplayBuffer";
        rc = gcmSetDisplayBuffer(i, v->offsets[i], v->pitch, v->width, v->height);
        if (rc) return rc;
    }
    gcmResetFlipStatus();
    return 0;
}

uint32_t *video_get_backbuffer(VideoContext *v) {
    return v->buffers[v->current_buffer];
}

void video_clear(VideoContext *v, uint32_t color) {
    uint32_t *fb = video_get_backbuffer(v);
    for (uint32_t i = 0; i < v->width * v->height; ++i) fb[i] = color;
}

int video_flip(VideoContext *v) {
    v->stage = "gcmSetFlip";
    int rc = gcmSetFlip(v->context, v->current_buffer);
    if (rc) return rc;
    rsxFlushBuffer(v->context);
    gcmSetWaitFlip(v->context);
    v->stage = "flip timeout";
    for (int i = 0; i < POLL_COUNT; ++i) {
        if (gcmGetFlipStatus() == 0) {
            gcmResetFlipStatus();
            v->current_buffer ^= 1;
            return 0;
        }
        if ((i % 16) == 0 && !check_running()) return CANCELLED;
        usleep(1000);
    }
    return TIMED_OUT;
}
