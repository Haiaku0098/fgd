#include "paint.h"
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int w, h, x, y, advance; const char *mask; } Glyph;
#include "glyphs.h"

static uint32_t *canvas, *scratch;
static int width, height;

static int sx(int x) { return (x * width + 640) / 1280; }
static int sy(int y) { return (y * height + 360) / 720; }

static uint32_t blend(uint32_t a, uint32_t b, unsigned alpha) {
    unsigned inv = 256 - alpha;
    unsigned rb = ((a & 0xff00ffu)*inv + (b & 0xff00ffu)*alpha) >> 8;
    unsigned g = ((a & 0xff00u)*inv + (b & 0xff00u)*alpha) >> 8;
    return 0xff000000u | (rb & 0xff00ffu) | (g & 0xff00u);
}

void paint_begin(VideoContext *v) {
    /* Text blends into ordinary PPU memory. Readback from RSX VRAM
       is expensive, so copy only the finished frame to the backbuffer. */
    width = v->width;
    height = v->height;
    if (!scratch) scratch = malloc((size_t)width * height * sizeof(*scratch));
    canvas = scratch ? scratch : video_get_backbuffer(v);
}

void paint_end(VideoContext *v) {
    if (scratch) memcpy(video_get_backbuffer(v), scratch, (size_t)width * height * sizeof(*scratch));
}

void paint_free(void) {
    free(scratch);
    canvas = scratch = NULL;
}

static void span(int left, int right, int y, uint32_t color) {
    if (y < 0 || y >= height) return;
    if (left < 0) left = 0;
    if (right > width) right = width;
    uint32_t *row = canvas + y * width;
    for (int x = left; x < right; ++x) row[x] = color;
}

void rect(int x, int y, int w, int h, uint32_t color) {
    int left = sx(x), right = sx(x+w), top = sy(y), end = sy(y+h);
    if (w > 0 && left == right) ++right;
    if (h > 0 && top == end) ++end;
    for (int i = top; i < end; ++i) span(left, right, i, color);
}

void panel(int x, int y, int w, int h, int radius, uint32_t from, uint32_t to) {
    int top = sy(y), bottom = sy(y+h), left = sx(x), right = sx(x+w);
    int r = sy(radius);
    if (r > (bottom-top)/2) r = (bottom-top)/2;
    if (r > (right-left)/2) r = (right-left)/2;
    for (int i = top; i < bottom; ++i) {
        int dy = i-top < r ? r-(i-top)-1 : bottom-i <= r ? r-(bottom-i) : 0;
        int edge = 0;
        while (dy > 0 && (r-edge)*(r-edge)+dy*dy > r*r) ++edge;
        uint32_t c = from == to ? from : blend(from, to, (i-top)*256/(bottom-top));
        span(left+edge, right-edge, i, c);
    }
}

void disc(int x, int y, int r, uint32_t from, uint32_t to) {
    panel(x-r, y-r, 2*r, 2*r, r, from, to);
}

void stroke(int x, int y, int x2, int y2, int thickness, uint32_t color) {
    int dx = abs(x2-x), dy = abs(y2-y), steps = dx > dy ? dx : dy;
    if (!steps) steps = 1;
    for (int i = 0; i <= steps; ++i)
        rect(x+(x2-x)*i/steps-thickness/2, y+(y2-y)*i/steps-thickness/2, thickness, thickness, color);
}

static const Glyph *get_glyph(unsigned char c) {
    if (c < 32 || c > 126) c = '?';
    return glyphs + c-32;
}

int text_width(const char *s, int size) {
    int advance = 0;
    while (*s) advance += get_glyph(*s++)->advance;
    return (advance * size + 13)/26;
}

static unsigned alpha_at(const Glyph *g, int x, int y) {
    if (x < 0 || x >= g->w || y < 0 || y >= g->h) return 0;
    int n = g->mask[g->w*y+x];
    return (unsigned)(n <= '9' ? n-'0' : n-'a'+10);
}

void paint_text(int x, int y, int size, uint32_t color, const char *text) {
    int advance = 0, base = sy(y+(size*4+2)/5);
    while (*text) {
        const Glyph *g = get_glyph(*text++);
        int left = sx(x+((advance+g->x)*size+13)/26);
        int right = sx(x+((advance+g->x+g->w)*size+13)/26);
        int top = base - sy((-g->y*size+13)/26);
        int w = right-left, h = sy((g->h*size+13)/26);
        advance += g->advance;
        if (!g->w || !g->h || w <= 0 || h <= 0) continue;
        /* Bilinear sampling of the compact four-bit glyph coverage. */
        int stepx = (g->w<<8)/w, stepy = (g->h<<8)/h;
        for (int j = 0; j < h; ++j) {
            if (top+j < 0 || top+j >= height) continue;
            int ty = stepy*j + stepy/2 - 128, gy = ty>>8, fy = ty&255;
            for (int i = 0; i < w; ++i) {
                if (left+i < 0 || left+i >= width) continue;
                int tx = stepx*i + stepx/2 - 128, gx = tx>>8, fx = tx&255;
                unsigned u = alpha_at(g,gx,gy)*(256-fx) + alpha_at(g,gx+1,gy)*fx;
                unsigned v = alpha_at(g,gx,gy+1)*(256-fx) + alpha_at(g,gx+1,gy+1)*fx;
                unsigned alpha = (u*(256-fy)+v*fy+1920)/3840;
                uint32_t *p = canvas + (top+j)*width + left+i;
                if (alpha) *p = blend(*p, color, alpha);
            }
        }
    }
}

void label(int x, int y, int size, uint32_t color, const char *fmt, ...) {
    char text[160];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    paint_text(x, y, size, color, text);
}

void centered(int x, int y, int size, uint32_t color, const char *text) {
    paint_text(x - text_width(text, size)/2, y, size, color, text);
}
