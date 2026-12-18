#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>
#include <rsx/rsx.h>

typedef struct {
    gcmContextData *context;
    uint32_t *buffers[2];
    uint32_t offsets[2];
    uint32_t width, height, pitch, current_buffer;
    const char *stage;
} VideoContext;

int video_init(VideoContext *vctx);
uint32_t *video_get_backbuffer(VideoContext *vctx);
void video_clear(VideoContext *vctx, uint32_t argb_color);
int video_flip(VideoContext *vctx);

#endif
