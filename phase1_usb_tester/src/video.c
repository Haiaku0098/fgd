#include "video.h"
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <sysutil/video.h>

#define CB_SIZE   (0x100000)          /* 1 MB Command Buffer */
#define HOST_SIZE (2 * 1024 * 1024)   /* 2 MB Host IO Memory */

int video_init(VideoContext *vctx) {
    memset(vctx, 0, sizeof(VideoContext));

    void *host_addr = memalign(1024 * 1024, HOST_SIZE);
    if (!host_addr) return -1;

    if (rsxInit(&vctx->context, CB_SIZE, HOST_SIZE, host_addr) != 0) {
        return -2;
    }

    videoState state;
    if (videoGetState(0, 0, &state) != 0) return -3;

    /* Gunakan 720p jika tersedia agar kompatibel & ringan di VRAM */
    uint8_t target_res = VIDEO_RESOLUTION_720;
    videoResolution res;
    if (videoGetResolution(target_res, &res) != 0) {
        target_res = state.displayMode.resolution;
        if (videoGetResolution(target_res, &res) != 0) return -4;
    }

    vctx->width  = res.width;
    vctx->height = res.height;
    vctx->pitch  = res.width * sizeof(uint32_t);

    videoConfiguration vconfig;
    memset(&vconfig, 0, sizeof(videoConfiguration));
    vconfig.resolution = target_res;
    vconfig.format     = VIDEO_BUFFER_FORMAT_XRGB;
    vconfig.pitch      = vctx->pitch;
    vconfig.aspect     = VIDEO_ASPECT_16_9;

    if (videoConfigure(0, &vconfig, NULL, 0) != 0) return -5;

    gcmSetFlipMode(GCM_FLIP_VSYNC);

    size_t buf_size = vctx->height * vctx->pitch;
    for (int i = 0; i < 2; i++) {
        vctx->buffers[i] = (uint32_t *)rsxMemalign(128, buf_size);
        if (!vctx->buffers[i]) return -6;
        memset(vctx->buffers[i], 0, buf_size);
        rsxAddressToOffset(vctx->buffers[i], &vctx->offsets[i]);
        gcmSetDisplayBuffer(i, vctx->offsets[i], vctx->pitch, vctx->width, vctx->height);
    }

    vctx->current_buffer = 0;
    gcmResetFlipStatus();
    return 0;
}

uint32_t *video_get_backbuffer(VideoContext *vctx) {
    return vctx->buffers[vctx->current_buffer];
}

void video_clear(VideoContext *vctx, uint32_t argb_color) {
    uint32_t *fb = video_get_backbuffer(vctx);
    uint32_t total_pixels = vctx->width * vctx->height;
    for (uint32_t i = 0; i < total_pixels; i++) {
        fb[i] = argb_color;
    }
}

void video_flip(VideoContext *vctx) {
    gcmSetFlip(vctx->context, vctx->current_buffer);
    rsxFlushBuffer(vctx->context);
    gcmSetWaitFlip(vctx->context);

    while (gcmGetFlipStatus() != 0) {
        usleep(500);
    }
    gcmResetFlipStatus();

    vctx->current_buffer ^= 1;
}
