#ifndef KM_MAPPER_H
#define KM_MAPPER_H

#include "inputs.h"

/* The order is part of the KMP2 profile format. */
enum Action {
    CROSS, CIRCLE, SQUARE, TRIANGLE, L1, R1, L2, R2, L3, R3, START, SELECT, PS_BUTTON,
    DP_UP, DP_LEFT, DP_DOWN, DP_RIGHT,
    LS_UP, LS_LEFT, LS_DOWN, LS_RIGHT, RS_UP, RS_LEFT, RS_DOWN, RS_RIGHT,
    ACTIONS
};
enum { KEY_CTRL = 0xe0, KEY_SHIFT, KEY_ALT, KEY_GUI, KEY_RCTRL, KEY_RSHIFT, KEY_RALT, KEY_RGUI, MAX_GAIN = 20 };

typedef struct {
    uint8_t key[ACTIONS], mouse[ACTIONS];  /* HID code or 0, mouse button 1..8 or 0 */
    uint8_t gain, invert, deadzone, mouse_target;  /* 0 right, 1 left, 2 disabled */
} Profile;

typedef struct {
    uint8_t down[ACTIONS];
    uint8_t lx, ly, rx, ry;
} Pad;

extern const char *const action_name[ACTIONS];
extern const Profile defaults, driving_defaults;
int bindable(unsigned key);
int bind_input(uint8_t bindings[ACTIONS], int action, uint8_t value);
void map_pad(Pad *pad, const Profile *profile, const Inputs *in);
void neutral_pad(Pad *pad);
const char *key_name(unsigned key, char text[8]);

#define KM_DIR "/dev_hdd0/game/KMUSB0001/USRDIR/"
#define KM_LOG "/dev_hdd0/tmp/km_mapper.log"
#define KM_HISTORY 8
#define KM_TEST_ID "GMPADTEST"
#define KM_TEST_FILE KM_DIR "km_test.bin"
#define KM_PING_FILE KM_DIR "km_ping.bin"
#define KM_PONG_FILE KM_DIR "km_pong.bin"
#define KM_LAST_FILE KM_DIR "km_last.bin"
typedef struct { uint64_t request; uint32_t major, minor; } PluginReply;
typedef char LastResult[96];
#define KM_LIVE_ARMED 0x31
#define KM_TEST_ARMED 0x23
#define KM_USB_ARMED 0x24
#define KM_HID_ARMED 0x27
/* An explicit USB match is a one-shot, five-byte request. Use a fixed
   byte order so the launcher, VSH module and host tests agree. */
static inline uint32_t hid_device_id(const uint8_t request[5]) {
    unsigned vid = request[1] * 256u + request[2], pid = request[3] * 256u + request[4];
    if (request[0] != KM_HID_ARMED || !vid || !pid || vid == 0xffff || pid == 0xffff)
        return 0;
    return (vid << 16) | pid;
}
typedef char TitleId[10];
typedef struct { TitleId ids[KM_HISTORY]; } TitleList;
int title_valid(const char *id);
int title_list(TitleList *list);
void remember_title(const char *id);
/* Fall back to global and then the PC defaults if no dedicated profile exists. */
int load_profile(Profile *profile, const char *id, int driving);
int save_profile(const Profile *profile, const char *id, int driving);
int km_read(const char *path, void *buf, unsigned size);
int km_write(const char *path, const void *buf, unsigned size);

#endif
