#ifndef KM_PAINT_H
#define KM_PAINT_H

#include "video.h"

/* UI coordinates are relative to a 1280 x 720 screen. */
#define BG     0xFF09131F
#define PANEL  0xFF101C2C
#define HEAD   0xFF1B2B40
#define EDGE   0xFF30455F
#define INK    0xFFF4F8FF
#define MUTED  0xFFA8BBD1
#define BLUE   0xFF57D4FF
#define GREEN  0xFF65EDB5
#define GOLD   0xFFFFCD70
#define RED    0xFFFF878B
#define PINK   0xFFF19CCC

void paint_begin(VideoContext *v);
void paint_end(VideoContext *v);
void paint_free(void);
void panel(int x, int y, int w, int h, int radius, uint32_t from, uint32_t to);
void disc(int x, int y, int r, uint32_t from, uint32_t to);
void stroke(int x, int y, int x2, int y2, int thickness, uint32_t color);
void rect(int x, int y, int w, int h, uint32_t color);
void paint_text(int x, int y, int size, uint32_t color, const char *text);
int text_width(const char *text, int size);
void label(int x, int y, int size, uint32_t color, const char *fmt, ...)
    __attribute__((format(printf, 5, 6)));
void centered(int x, int y, int size, uint32_t color, const char *text);

#endif
