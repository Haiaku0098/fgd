#pragma once
/* A USB service offering a boot keyboard to the registered driver.
   Production PRX uses the SDK imports. RPCS3 still supplies pad readback. */
static usbLddOps *driver;
static int control_stage, driver_error, control_error, report_size = 8;
static int usb_init_result, usb_end_count, targeted;
static usbInterfaceDescriptor second;
static int have_second, expected_index;
static unsigned char packet[8];
static usbDoneCallback delayed;
static int delay_done;
static usbConfigDescriptor config = { .bLength=9, .bNumInterfaces=1, .bConfigurationValue=1 };
static usbInterfaceDescriptor iface = { .bLength=9, .bNumEndpoints=1, .bInterfaceClass=3,
                                         .bInterfaceSubClass=1, .bInterfaceProtocol=1 };
s32 usbInit(void) { return usb_init_result; }
s32 usbEnd(void) { assert(!driver); ++usb_end_count; return 0; }
s32 usbRegisterLdd(usbLddOps *ops) {
    assert(!driver);
    if (driver_error) return driver_error;
    driver = ops;
    return 0;
}
s32 usbUnregisterLdd(usbLddOps *ops) {
    assert(driver == ops);
    driver = NULL;
    return 0;
}
s32 usbRegisterExtraLdd(usbLddOps *ops, u16 vid, u16 pid) {
    assert(!targeted && vid == 0x1234 && pid == 0xabcd);
    int rc = usbRegisterLdd(ops);
    targeted = !rc;
    return rc;
}
s32 usbUnregisterExtraLdd(usbLddOps *ops) {
    assert(targeted);
    targeted = 0;
    return usbUnregisterLdd(ops);
}
void *usbScanStaticDescriptor(s32 id, void *pos, unsigned char type) {
    if (type == USB_DESCRIPTOR_TYPE_CONFIG && !pos) return &config;
    if (type == USB_DESCRIPTOR_TYPE_INTERFACE && !pos) return &iface;
    if (type == USB_DESCRIPTOR_TYPE_INTERFACE && pos == &iface && have_second) return &second;
    return NULL;
}
s32 usbOpenPipe(s32 id, usbEndpointDescriptor *endpoint) {
    assert(id == 9 && !endpoint);
    control_stage = 0;
    return 11;
}
s32 usbClosePipe(s32 pipe) { assert(pipe == 11); return 0; }
s32 usbControlTransfer(s32 pipe, usbDeviceRequest *r, void *data, usbDoneCallback cb, void *arg) {
    assert(pipe == 11 && r->wIndex == (control_stage ? expected_index : 0));
    if (control_error) return control_error;
    if (control_stage == 0) {
        assert(!data && !r->bmRequestType && r->bRequest == 9 && r->wValue == config.bConfigurationValue);
        control_stage++;
    } else if (control_stage == 1) {
        assert(!data && r->bmRequestType == 0x21 && r->bRequest == 11 && !r->wValue);
        control_stage++;
    } else {
        assert(r->bmRequestType == 0xa1 && r->bRequest == 1 && r->wLength == 8 && r->wValue == 0x100);
        memcpy(data, packet, 8);
    }
    if (delay_done) delayed = cb;
    else cb(0, data ? report_size : 0, arg);
    return 0;
}
