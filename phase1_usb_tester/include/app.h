#ifndef KM_APP_H
#define KM_APP_H

#include "virtual_pad.h"
#include "video.h"

typedef enum { LIVE, USB, EDIT, CAPTURE, RESET, QUIT, PROFILES, TYPE_ID, LAUNCH, MODIFIER } Screen;
enum { ALL, ANALOG, DPAD, BUTTONS, CATEGORIES };
extern const int category_start[CATEGORIES], category_size[CATEGORIES];

typedef struct {
    Screen screen;
    Profile profile, saved;
    TitleId title, typed;
    TitleList games;
    int game_count, game_row, driving, dedicated;
    uint8_t launch_mode, modifier, held_mods;
    char usb_id[9];
    int category, selected, wait_release, swapped;
    const char *notice;
    uint8_t previous[256], previous_buttons;
    uint16_t previous_pad;
    int paused;
    Pad pad;
    VirtualPad output;
} App;

void app_init(App *a);
int app_frame(App *a, const Inputs *in, int paused);
void draw_controller(const App *a);
void draw(VideoContext *v, const App *a, const Inputs *in);

#endif
