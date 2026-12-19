#include "mapper.h"
#include <stdio.h>
#include <string.h>

/* Keep the previous copy intact if power is lost during a write. Only
   fixed-width byte fields go on disk, shared by the PPU and host tests. */
#define DIR "/dev_hdd0/game/KMUSB0001/USRDIR/"
static const char *const paths[] = { DIR "km_map0.bin", DIR "km_map1.bin" };
typedef struct {
    uint8_t magic[4], generation;
    Profile data;
    uint8_t check;
} Record;
static int current = -1;
static uint8_t generation;

static uint8_t checksum(const Record *r) {
    uint8_t sum = 0;
    const uint8_t *bytes = (const uint8_t *)r;
    for (size_t i = 0; i < sizeof(*r) - 1; ++i)
        sum = (uint8_t)(sum * 31u + bytes[i]);
    return sum;
}

static int valid(const Profile *p) {
    if (!p->gain || p->gain > MAX_GAIN || p->invert > 1 || p->deadzone > 10 || p->mouse_target > 2) return 0;
    for (int i = 0; i < ACTIONS; ++i) {
        if ((p->key[i] && !bindable(p->key[i])) || p->mouse[i] > 8) return 0;
        for (int j = 0; j < i; ++j) {
            if (p->key[i] && p->key[i] == p->key[j]) return 0;
            if (p->mouse[i] && p->mouse[i] == p->mouse[j]) return 0;
        }
    }
    return 1;
}

static int read_record(int index, Record *r) {
    FILE *f = fopen(paths[index], "rb");
    if (!f) return 0;
    int ok = fread(r, sizeof(*r), 1, f) == 1 && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(r->magic, "KMP1", 4) || r->check != checksum(r) || !valid(&r->data))
        return -1;
    return 1;
}

int load_profile(Profile *p) {
    Record a, b;
    int first = read_record(0, &a), second = read_record(1, &b);
    current = -1;
    generation = 0;
    *p = defaults;
    if (second == 1 && (first != 1 || (uint8_t)(b.generation - a.generation) == 1)) {
        *p = b.data;
        current = 1;
        generation = b.generation;
    } else if (first == 1) {
        *p = a.data;
        current = 0;
        generation = a.generation;
    } else return first < 0 || second < 0 ? -1 : 0;
    return 1;
}

int save_profile(const Profile *p) {
    if (!valid(p)) return 0;
    int next = current == 0 ? 1 : 0;
    Record r = { {'K','M','P','1'}, (uint8_t)(generation + 1), *p, 0 }, verify;
    r.check = checksum(&r);
    FILE *f = fopen(paths[next], "wb");
    if (!f) return 0;
    int ok = fwrite(&r, sizeof(r), 1, f) == 1;
    if (fclose(f) || !ok || read_record(next, &verify) != 1 || memcmp(&r, &verify, sizeof(r)))
        return 0;
    current = next;
    generation = r.generation;
    return 1;
}
