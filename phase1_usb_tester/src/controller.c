#include "app.h"
#include "paint.h"

/* Live controller diagram. Geometry stays independent of the chosen key. */
#define SHADOW 0xFF050A13
#define RIM    0xFF607188
#define DARK   0xFF151F2C
#define CAP    0xFF455267

static uint32_t accent(const App *a, int action) {
    if (a->screen == LIVE) return a->pad.down[action] ? GREEN : 0;
    if (a->selected != action) return 0;
    return a->screen == CAPTURE ? GOLD : BLUE;
}

static void button(const App *a, int action, int x, int y, int w, int h, const char *name) {
    uint32_t c = accent(a, action);
    panel(x-w/2-2, y-h/2-2, w+4, h+4, 6, c ? c : SHADOW, c ? c : SHADOW);
    panel(x-w/2, y-h/2, w, h, 5, c ? 0xFF216383 : CAP, DARK);
    centered(x, y-8, 15, c ? INK : 0xFFD2DBEA, name);
}

static void face(const App *a, int action, int x, int y, uint32_t color) {
    uint32_t c = accent(a, action);
    if (c) {
        disc(x, y, 22, 0xFF235368, 0xFF19485F);
        color = c;
    }
    disc(x, y, 18, c ? c : SHADOW, c ? c : RIM);
    disc(x, y, 15, c ? 0xFF17384D : CAP, DARK);
    if (action == CIRCLE) {
        disc(x, y, 10, color, color);
        disc(x, y, 7, 0xFF293749, 0xFF263545);
    } else if (action == CROSS) {
        stroke(x-7, y-7, x+7, y+7, 3, color);
        stroke(x-7, y+7, x+7, y-7, 3, color);
    } else if (action == TRIANGLE) {
        stroke(x, y-9, x-9, y+7, 3, color);
        stroke(x, y-9, x+9, y+7, 3, color);
        rect(x-9, y+6, 19, 3, color);
    } else {
        rect(x-8, y-8, 17, 17, color);
        rect(x-5, y-5, 11, 11, 0xFF293749);
    }
}

static void grip(int sign) {
    /* Taper the handles away from the sticks, shading each horizontal
       band across the grip instead of painting a flat rectangle. */
    int x = 315 + sign*130;
    for (int j = 0; j < 170; ++j) {
        int t = j > 121 ? 121 : j;
        int pos = x + sign*(t*48/121);
        int half = 70 - t*22/121;
        if (j > 121) {
            int dy = j-121;
            while (half > 0 && half*half+dy*dy > 48*48) --half;
        }
        if (half < 1) continue;
        rect(pos-half, 290+j, half*2, 1, SHADOW);
        for (int band = 0; band < 22; ++band) {
            int left = pos-half+2+(half-2)*2*band/22;
            int right = pos-half+2+(half-2)*2*(band+1)/22;
            unsigned light = (22-band)*band*(180-j)/850;
            uint32_t color = 0xFF1B2738 + light*0x010101u;
            if (right > left) rect(left, 290+j, right-left, 1, color);
        }
    }
}

static void analog(const App *a, int right) {
    int x = right ? 386 : 244, y = 367;
    uint8_t ax = right ? a->pad.rx : a->pad.lx, ay = right ? a->pad.ry : a->pad.ly;
    int button_id = right ? R3 : L3, start = right ? RS_UP : LS_UP;
    int dx = ((int)ax - 128)*12/127, dy = ((int)ay - 128)*12/127;
    uint32_t c = accent(a, button_id);
    if (a->screen != LIVE && a->selected >= start && a->selected < start+4) {
        int dir = a->selected-start;
        dx = dir == 1 ? -12 : dir == 3 ? 12 : 0;
        dy = dir == 0 ? -12 : dir == 2 ? 12 : 0;
        c = accent(a, a->selected);
    } else if (ax != 128 || ay != 128) c = GREEN;
    disc(x, y, 48, CAP, SHADOW);
    disc(x, y, 44, c ? c : DARK, c ? c : RIM);
    disc(x, y, 41, SHADOW, 0xFF263141);
    disc(x+dx, y+dy, 29, RIM, SHADOW);
    disc(x+dx, y+dy, 26, 0xFF4D5B6E, 0xFF253143);
    disc(x+dx, y+dy, 22, DARK, 0xFF3A485F);
    centered(x+dx, y+dy-8, 16, c ? c : INK, right ? "R3" : "L3");
    rect(x, y+47, 1, 15, EDGE);
    label(x-39, 433, 16, c ? c : MUTED, "%3d  /  %3d", ax, ay);
}

void draw_controller(const App *a) {
    grip(-1);
    grip(1);
    panel(181, 220, 268, 146, 21, RIM, SHADOW);
    panel(184, 224, 262, 137, 18, CAP, 0xFF242E40);
    for (int side = 0; side < 2; ++side) {
        int x = side ? 445 : 185;
        panel(x-42, 179, 84, 90, 21, RIM, DARK);
        button(a, side ? R2 : L2, x, 180, 63, 24, side ? "R2" : "L2");
        button(a, side ? R1 : L1, x, 209, 76, 24, side ? "R1" : "L1");
        disc(x, 294, 71, RIM, SHADOW);
        disc(x, 294, 68, 0xFF48556A, 0xFF263143);
        disc(x, 294, 61, 0xFF273246, 0xFF364358);
    }
    button(a, DP_UP, 185, 264, 23, 29, "");
    button(a, DP_DOWN, 185, 324, 23, 29, "");
    button(a, DP_LEFT, 155, 294, 29, 23, "");
    button(a, DP_RIGHT, 215, 294, 29, 23, "");
    face(a, TRIANGLE, 445, 255, GREEN);
    face(a, SQUARE, 406, 294, PINK);
    face(a, CIRCLE, 484, 294, RED);
    face(a, CROSS, 445, 333, 0xFF8FB8FF);
    centered(315, 238, 15, MUTED, "K & M");
    centered(273, 264, 13, INK, "SELECT");
    centered(357, 264, 13, INK, "START");
    button(a, SELECT, 273, 293, 29, 14, "");
    button(a, START, 357, 293, 28, 14, "");
    uint32_t ps = accent(a, PS_BUTTON);
    disc(315, 319, 18, ps ? ps : RIM, ps ? ps : SHADOW);
    disc(315, 319, 15, ps ? 0xFF17384D : CAP, DARK);
    centered(315, 311, 15, ps ? ps : MUTED, "PS");
    char key[8];
    centered(315, 344, 14, ps ? ps : INK, key_name(a->profile.key[PS_BUTTON], key));
    analog(a, 0);
    analog(a, 1);
}
