#include "mapper.h"
#include <stdio.h>

/* The XMB module supplies its own I/O adapters without newlib FILE streams. */
int km_read(const char *path, void *buf, unsigned size) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fread(buf, 1, size, f) == size && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    return ok ? 1 : -1;
}

int km_write(const char *path, const void *buf, unsigned size) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(buf, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}
