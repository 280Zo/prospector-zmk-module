/* SPDX-License-Identifier: MIT */
#define DT_DRV_COMPAT zmk_input_processor_usb_awake

#include <drivers/input_processor.h>
#include <zephyr/device.h>
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/usb.h>
#endif

/* ZMK answers every report with a wake request while the computer sleeps, so the smallest
 * trackball movement would wake it. */
static int usb_awake_handle_event(const struct device *dev, struct input_event *event,
                                  uint32_t param1, uint32_t param2,
                                  struct zmk_input_processor_state *state) {
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
    if (zmk_usb_get_status() == USB_DC_SUSPEND) {
        /* A layer override turns STOP into "carry on", and sync is what sends the report. */
        event->value = 0;
        event->sync = false;
        return ZMK_INPUT_PROC_STOP;
    }
#endif
    return ZMK_INPUT_PROC_CONTINUE;
}

static const struct zmk_input_processor_driver_api usb_awake_api = {
    .handle_event = usb_awake_handle_event,
};

#define USB_AWAKE_INST(n)                                                                          \
    DEVICE_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                                  \
                          CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &usb_awake_api);

DT_INST_FOREACH_STATUS_OKAY(USB_AWAKE_INST)
