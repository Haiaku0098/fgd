#ifndef KM_HID_H
#define KM_HID_H
#include "mapper.h"

typedef enum { HID_IDLE, HID_WAIT, HID_READY, HID_MOVED, HID_NONE, HID_ERROR,
               HID_LEFT, HID_TIMEOUT, HID_BAD, HID_MENU } HidStatus;

/* One boot keyboard offered to us by the USB service. Single-session test. */
/* Zero uses generic matching. A user-supplied VID/PID narrows registration. */
HidStatus hid_begin(int64_t now, uint32_t usb_id);
char hid_reason(void);
HidStatus hid_poll(int64_t now, Pad *pad);
void hid_end(void);
int hid_can_unload(void);
unsigned hid_error(void);
#endif
