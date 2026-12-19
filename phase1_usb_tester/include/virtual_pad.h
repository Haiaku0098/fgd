#ifndef KM_VIRTUAL_PAD_H
#define KM_VIRTUAL_PAD_H

#include "mapper.h"

typedef struct {
    int initialized, handle, port;
    const char *failed;
    unsigned error, read_error;
    int verified;
} VirtualPad;

void virtual_init(VirtualPad *v);
void virtual_open(VirtualPad *v, int init_error);
void virtual_send(VirtualPad *v, const Pad *pad);
void virtual_close(VirtualPad *v);

#endif
