#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>
#include <rsx/rsx.h>

typedef struct {
    gcmContextData *context;
    uint32_t *buffers[2];
    uint32_t offsets[2];
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t current_buffer;
} VideoContext;

int video_init(VideoContext *vctx);
uint32_t *video_get_backbuffer(VideoContext *vctx);
void video_clear(VideoContext *vctx, uint32_t argb_color);
void video_flip(VideoContext *vctx);

#endif /* VIDEO_H */
