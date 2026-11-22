#ifndef FONT8X8_H
#define FONT8X8_H

#include <stdint.h>
#include "video.h"

void gfx_draw_rect(VideoContext *vctx, int x, int y, int w, int h, uint32_t color);
void gfx_draw_char(VideoContext *vctx, int x, int y, char c, uint32_t color, int scale);
void gfx_draw_string(VideoContext *vctx, int x, int y, const char *str, uint32_t color, int scale);

#endif /* FONT8X8_H */
