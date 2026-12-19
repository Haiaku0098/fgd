#include "mapper.h"
#include <stdio.h>
#include <string.h>

/* Original 58-byte KMP1 record, including both v1.10 global files. */
typedef struct {
    uint8_t magic[4], generation;
    Profile data;
    uint8_t check;
} Record;
typedef char verify_kmp1_size[sizeof(Record) == 58 ? 1 : -1];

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

int title_valid(const char *id) {
    if (!id) return 0;
    for (int i = 0; i < 9; ++i) {
        if (!((id[i] >= 'A' && id[i] <= 'Z') || (id[i] >= '0' && id[i] <= '9')))
            return 0;
    }
    return id[9] == 0 && strcmp(id, "KMUSB0001") != 0;
}

int title_list(TitleList *list) {
    TitleList raw;
    int count = 0;
    memset(list, 0, sizeof(*list));
    if (km_read(KM_DIR "km_titles.bin", &raw, sizeof(raw)) == 1) {
        for (int i = 0; i < KM_HISTORY; ++i)
            if (title_valid(raw.ids[i])) memcpy(list->ids[count++], raw.ids[i], sizeof(TitleId));
    }
    return count;
}

void remember_title(const char *id) {
    if (!title_valid(id)) return;
    TitleList list;
    int count = title_list(&list), at = 0;
    while (at < count && strcmp(list.ids[at], id)) ++at;
    if (!at && count) return;
    if (at == KM_HISTORY) --at;
    for (int i = at; i > 0; --i) memcpy(list.ids[i], list.ids[i-1], sizeof(TitleId));
    memcpy(list.ids[0], id, sizeof(TitleId));
    km_write(KM_DIR "km_titles.bin", &list, sizeof(list));
}

static void filename(char path[96], const char *id, int driving, int slot) {
    snprintf(path, 96, KM_DIR "km_%s%s%s%d.bin", id, id[0] ? "_" : "",
             driving ? "car" : "map", slot);
}

static int read_record(const char *id, int driving, int slot, Record *r) {
    char path[96];
    filename(path, id, driving, slot);
    int result = km_read(path, r, sizeof(*r));
    if (result != 1) return result;
    if (memcmp(r->magic, "KMP1", 4) || r->check != checksum(r) || !valid(&r->data))
        return -1;
    return 1;
}

/* Determine the current slot per title and mode, including generation rollover. */
static int newest(const char *id, int driving, Record *out, int *slot) {
    Record a, b;
    int first = read_record(id, driving, 0, &a);
    int second = read_record(id, driving, 1, &b);
    if (second == 1 && (first != 1 || (uint8_t)(b.generation - a.generation) == 1)) {
        *out = b;
        *slot = 1;
    } else if (first == 1) {
        *out = a;
        *slot = 0;
    } else return first < 0 || second < 0 ? -1 : 0;
    return 1;
}

int load_profile(Profile *p, const char *id, int driving) {
    *p = driving ? driving_defaults : defaults;
    if (*id && !title_valid(id)) return -1;
    Record r;
    int slot;
    int found = newest(id, driving, &r, &slot);
    if (found == 1) *p = r.data;
    else if (*id && newest("", driving, &r, &slot) == 1) *p = r.data;
    return found;
}

int save_profile(const Profile *p, const char *id, int driving) {
    if (!valid(p) || (*id && !title_valid(id))) return 0;
    Record old, verify;
    int slot = 1;
    int exists = newest(id, driving, &old, &slot);
    uint8_t generation = exists == 1 ? (uint8_t)(old.generation + 1) : 1;
    Record r = { {'K','M','P','1'}, generation, *p, 0 };
    r.check = checksum(&r);
    char path[96];
    filename(path, id, driving, 1-slot);
    if (!km_write(path, &r, sizeof(r)) || read_record(id, driving, 1-slot, &verify) != 1 ||
        memcmp(&r, &verify, sizeof(r))) return 0;
    if (*id) remember_title(id);
    return 1;
}
