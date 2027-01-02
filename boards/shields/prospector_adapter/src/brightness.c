#include <zephyr/device.h>
#include <zephyr/drivers/led.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <prospector/brightness.h>
#include <zephyr/logging/log.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>

#include "brightness_toast.h"

LOG_MODULE_REGISTER(als, CONFIG_ZMK_LOG_LEVEL);

static const struct device *pwm_leds_dev = DEVICE_DT_GET_ONE(pwm_leds);
#define DISP_BL DT_NODE_CHILD_IDX(DT_NODELABEL(disp_bl))

static int set_backlight_brightness(uint8_t brightness) {
    int rc = led_set_brightness(pwm_leds_dev, DISP_BL, brightness);
    if (rc != 0) {
        LOG_ERR("Failed to set brightness: %d", rc);
    }

    return rc;
}

#ifdef CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR
#define PROSPECTOR_DEFAULT_BRIGHTNESS 100
#define PROSPECTOR_DEFAULT_AUTO_MODE true
#else
#define PROSPECTOR_DEFAULT_BRIGHTNESS CONFIG_PROSPECTOR_FIXED_BRIGHTNESS
#define PROSPECTOR_DEFAULT_AUTO_MODE false
#endif

static uint8_t target_brightness = PROSPECTOR_DEFAULT_BRIGHTNESS;
static uint8_t displayed_brightness = PROSPECTOR_DEFAULT_BRIGHTNESS;
static bool backlight_active = true;
static bool auto_brightness_enabled = PROSPECTOR_DEFAULT_AUTO_MODE;
static int32_t ambient_light_value;
static bool ambient_light_valid;
static uint32_t feedback_sequence;
K_MUTEX_DEFINE(brightness_lock);
/* Serialize whole updates/fades across key events, hold-repeat work, ALS and
 * activity events; brightness_lock still protects short-lived state reads. */
K_MUTEX_DEFINE(brightness_update_lock);

#define PWM_MIN 1   // Minimum PWM duty cycle (%) - keep display visible
#define PWM_MAX 100 // Maximum PWM duty cycle (%)

#define FADE_STEP 1
#define FADE_SLEEP_BRIGHTEN_MS 3
#define FADE_SLEEP_DARKEN_MS 10

static uint8_t clamp_brightness(uint8_t brightness) { return CLAMP(brightness, PWM_MIN, PWM_MAX); }

static void set_displayed_brightness(uint8_t brightness) {
    k_mutex_lock(&brightness_lock, K_FOREVER);
    displayed_brightness = brightness;
    k_mutex_unlock(&brightness_lock);
}

static int bl_fade(uint8_t source, uint8_t target) {
    bool increasing = target > source;
    uint8_t brightness = source;

    if (source == target) {
        set_displayed_brightness(target);
        return 0;
    }

    while ((increasing && brightness < target) || (!increasing && brightness > target)) {
        int rc;

        if (increasing) {
            brightness = MIN(brightness + FADE_STEP, target);
        } else {
            brightness = MAX(brightness - FADE_STEP, target);
        }

        rc = set_backlight_brightness(brightness);
        if (rc != 0) {
            return rc;
        }

        set_displayed_brightness(brightness);
        k_msleep(increasing ? FADE_SLEEP_BRIGHTEN_MS : FADE_SLEEP_DARKEN_MS);
    }

    return 0;
}

static int set_target_brightness_locked(uint8_t brightness, bool manual_mode) {
    uint8_t source;
    uint8_t target = clamp_brightness(brightness);
    bool active;
    uint32_t sequence = 0;

    k_mutex_lock(&brightness_lock, K_FOREVER);
    /* An ALS sample may have been collected before a manual command or idle
     * event; recheck its eligibility after acquiring the update lock. */
    if (!manual_mode && (!auto_brightness_enabled || !backlight_active)) {
        k_mutex_unlock(&brightness_lock);
        return 0;
    }
    if (manual_mode) {
        auto_brightness_enabled = false;
    }
    target_brightness = target;
    source = displayed_brightness;
    active = backlight_active;
    if (manual_mode) {
        sequence = ++feedback_sequence;
    }
    k_mutex_unlock(&brightness_lock);

    if (manual_mode) {
        prospector_brightness_toast_request(sequence, target, false, active);
    }
    if (!active) {
        return 0;
    }

    return bl_fade(source, target);
}

static int set_target_brightness(uint8_t brightness, bool manual_mode) {
    k_mutex_lock(&brightness_update_lock, K_FOREVER);
    int rc = set_target_brightness_locked(brightness, manual_mode);
    k_mutex_unlock(&brightness_update_lock);
    return rc;
}

int prospector_brightness_auto_on(void) {
#ifdef CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR
    k_mutex_lock(&brightness_lock, K_FOREVER);
    auto_brightness_enabled = true;
    uint8_t target = target_brightness;
    bool active = backlight_active;
    uint32_t sequence = ++feedback_sequence;
    k_mutex_unlock(&brightness_lock);
    prospector_brightness_toast_request(sequence, target, true, active);
    return 0;
#else
    return -ENOTSUP;
#endif
}

int prospector_brightness_manual_on(void) {
    k_mutex_lock(&brightness_lock, K_FOREVER);
    auto_brightness_enabled = false;
    uint8_t target = target_brightness;
    bool active = backlight_active;
    uint32_t sequence = ++feedback_sequence;
    k_mutex_unlock(&brightness_lock);
    prospector_brightness_toast_request(sequence, target, false, active);
    return 0;
}

int prospector_brightness_toggle_auto(void) {
#ifdef CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR
    k_mutex_lock(&brightness_lock, K_FOREVER);
    auto_brightness_enabled = !auto_brightness_enabled;
    bool automatic = auto_brightness_enabled;
    uint8_t target = target_brightness;
    bool active = backlight_active;
    uint32_t sequence = ++feedback_sequence;
    k_mutex_unlock(&brightness_lock);
    prospector_brightness_toast_request(sequence, target, automatic, active);
    return 0;
#else
    return -ENOTSUP;
#endif
}

int prospector_brightness_set_manual(uint8_t brightness) {
    return set_target_brightness(brightness, true);
}

int prospector_brightness_manual_step(int direction) {
    uint8_t next;

    k_mutex_lock(&brightness_update_lock, K_FOREVER);
    k_mutex_lock(&brightness_lock, K_FOREVER);
    /* Land on multiples of the step (43 -> 45 up, 40 down), so values from Auto
     * or SET rejoin the grid on the first press. */
    const int step = CONFIG_PROSPECTOR_BRIGHTNESS_STEP;
    int current = target_brightness;
    if (direction > 0) {
        next = MIN((current / step + 1) * step, PWM_MAX);
    } else {
        next = MAX(((current + step - 1) / step - 1) * step, PWM_MIN);
    }
    k_mutex_unlock(&brightness_lock);

    int rc = set_target_brightness_locked(next, true);
    k_mutex_unlock(&brightness_update_lock);
    return rc;
}

bool prospector_brightness_is_auto(void) {
    bool enabled;

    k_mutex_lock(&brightness_lock, K_FOREVER);
    enabled = auto_brightness_enabled;
    k_mutex_unlock(&brightness_lock);

    return enabled;
}

uint8_t prospector_brightness_get_displayed(void) {
    uint8_t brightness;

    k_mutex_lock(&brightness_lock, K_FOREVER);
    brightness = displayed_brightness;
    k_mutex_unlock(&brightness_lock);

    return brightness;
}

uint8_t prospector_brightness_get_target(void) {
    uint8_t brightness;

    k_mutex_lock(&brightness_lock, K_FOREVER);
    brightness = target_brightness;
    k_mutex_unlock(&brightness_lock);

    return brightness;
}

bool prospector_brightness_get_ambient_light(int32_t *value) {
    bool valid;

    if (value == NULL) {
        return false;
    }

    k_mutex_lock(&brightness_lock, K_FOREVER);
    *value = ambient_light_value;
    valid = ambient_light_valid;
    k_mutex_unlock(&brightness_lock);

    return valid;
}

#ifdef CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR

#define SENSOR_MIN 0   // Minimum sensor reading
#define SENSOR_MAX 100 // Maximum sensor reading

#define FADE_THRESHOLD 10

#define NORMAL_SAMPLE_SLEEP_MS 100
#define FAILED_SAMPLE_SLEEP_MS 1000

#define BURST_SAMPLE_SLEEP_MS 30
#define BURST_SAMPLE_TIMEOUT 10
#define BURST_SAMPLE_CONSECUTIVE 3

/* round(1 + 99 * (reading / 100)^0.8): lifts typical indoor readings (19 -> 27%)
 * while keeping darkness at 1% and bright light at 100%. */
static const uint8_t light_to_pwm[SENSOR_MAX + 1] = {
    1,  3,  5,  7,  9,  10, 11, 13, 14, 15, 17, 18, 19, 20,  22, 23, 24, 25, 26, 27, 28,
    29, 30, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43,  44, 45, 46, 47, 48, 49, 50,
    50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 61, 62,  63, 64, 65, 66, 67, 68, 69,
    69, 70, 71, 72, 73, 74, 75, 75, 76, 77, 78, 79, 80, 80,  81, 82, 83, 84, 85, 85, 86,
    87, 88, 89, 90, 90, 91, 92, 93, 94, 94, 95, 96, 97, 98,  98, 99, 100,
};

uint8_t map_light_to_pwm(int32_t sensor_reading) {
    if (sensor_reading < SENSOR_MIN) {
        return PWM_MIN; // Default to minimum brightness on error
    }
    if (sensor_reading > SENSOR_MAX) {
        sensor_reading = SENSOR_MAX;
    }
    return light_to_pwm[sensor_reading];
}

/* A run of failed reads logs its first error and its recovery, not every attempt. */
static int read_light(const struct device *dev, struct sensor_value *intensity, bool *failing) {
    int rc = sensor_sample_fetch(dev);

    if (rc != 0) {
        if (!*failing) {
            LOG_ERR("sensor_sample_fetch failed: %d", rc);
        }
    } else {
        rc = sensor_channel_get(dev, SENSOR_CHAN_LIGHT, intensity);
        if (rc != 0 && !*failing) {
            LOG_ERR("Cannot read ALS data: %d", rc);
        }
    }

    if (rc == 0 && *failing) {
        LOG_INF("Light sensor readings resumed");
    }
    *failing = rc != 0;

    return rc;
}

extern void als_thread(void *d0, void *d1, void *d2) {
    ARG_UNUSED(d0);
    ARG_UNUSED(d1);
    ARG_UNUSED(d2);

    const struct device *dev;
    struct sensor_value intensity;
    uint8_t mapped_brightness;
    bool read_failing = false;

    dev = DEVICE_DT_GET_ONE(avago_apds9960);
    if (!device_is_ready(dev)) {
        /* Only Auto needs this thread. Brightness keys and the activity fade set the
         * backlight themselves, and the light reading stays marked invalid. */
        LOG_ERR("Light sensor is not ready; it will not be sampled");
        return;
    }

    // led_set_brightness(pwm_leds_dev, DISP_BL, 100);

    while (1) {

        k_msleep(read_failing ? FAILED_SAMPLE_SLEEP_MS : NORMAL_SAMPLE_SLEEP_MS);

        uint8_t compare_brightness;
        bool active;
        bool auto_enabled;

        k_mutex_lock(&brightness_lock, K_FOREVER);
        active = backlight_active;
        auto_enabled = auto_brightness_enabled;
        compare_brightness = target_brightness;
        k_mutex_unlock(&brightness_lock);

        if (!active || !auto_enabled) {
            continue;
        }

        if (read_light(dev, &intensity, &read_failing) != 0) {
            continue;
        }

        k_mutex_lock(&brightness_lock, K_FOREVER);
        ambient_light_value = intensity.val1;
        ambient_light_valid = true;
        k_mutex_unlock(&brightness_lock);

        // LOG_INF("ambient light intensity %d", intensity.val1);

        mapped_brightness = map_light_to_pwm(intensity.val1);
        // LOG_INF("NORMAL: mapped PWM duty cycle %d\n", mapped_brightness);

        if (abs(mapped_brightness - compare_brightness) > FADE_THRESHOLD) {
            uint8_t integrator = 0;

            for (int i = 0; i < BURST_SAMPLE_TIMEOUT; i++) {
                uint8_t burst_compare_brightness;

                k_msleep(BURST_SAMPLE_SLEEP_MS);

                if (read_light(dev, &intensity, &read_failing) != 0) {
                    /* The next attempt then waits the failed period, not the burst's. */
                    break;
                }

                k_mutex_lock(&brightness_lock, K_FOREVER);
                ambient_light_value = intensity.val1;
                ambient_light_valid = true;
                k_mutex_unlock(&brightness_lock);

                mapped_brightness = map_light_to_pwm(intensity.val1);
                // LOG_INF("BURST: mapped PWM duty cycle %d\n", mapped_brightness);

                k_mutex_lock(&brightness_lock, K_FOREVER);
                active = backlight_active;
                auto_enabled = auto_brightness_enabled;
                burst_compare_brightness = target_brightness;
                k_mutex_unlock(&brightness_lock);

                if (!active || !auto_enabled) {
                    break;
                }

                if (abs(mapped_brightness - burst_compare_brightness) > FADE_THRESHOLD) {
                    integrator++;
                    // printk("integrator at: %d", integrator);
                    if (integrator >= BURST_SAMPLE_CONSECUTIVE) {
                        int rc = set_target_brightness(mapped_brightness, false);
                        if (rc != 0) {
                            LOG_ERR("Failed to fade brightness: %d", rc);
                        }
                        // LOG_INF("SETTING NEW BRIGHTNESS: %d", mapped_brightness);
                        break;
                    }
                }
            }
        }
        // led_set_brightness(pwm_leds_dev, DISP_BL,
        // map_light_to_pwm(intensity.val1));
    }
}

static int als_brightness_activity_listener(const zmk_event_t *eh) {
    struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);

    if (ev == NULL) {
        return -ENOTSUP;
    }

    switch (ev->state) {
    case ZMK_ACTIVITY_ACTIVE: {
        k_mutex_lock(&brightness_update_lock, K_FOREVER);
        k_mutex_lock(&brightness_lock, K_FOREVER);
        backlight_active = true;
        uint8_t restore_brightness = target_brightness;
        uint32_t sequence = ++feedback_sequence;
        k_mutex_unlock(&brightness_lock);
        prospector_brightness_toast_request(sequence, restore_brightness, false, false);
        int rc = bl_fade(0, restore_brightness);
        k_mutex_unlock(&brightness_update_lock);
        return rc;
    }
    case ZMK_ACTIVITY_IDLE:
    case ZMK_ACTIVITY_SLEEP: {
        k_mutex_lock(&brightness_update_lock, K_FOREVER);
        k_mutex_lock(&brightness_lock, K_FOREVER);
        uint8_t source_brightness = displayed_brightness;
        backlight_active = false;
        uint32_t sequence = ++feedback_sequence;
        k_mutex_unlock(&brightness_lock);

        prospector_brightness_toast_request(sequence, 0, false, false);
        int rc = bl_fade(source_brightness, 0);
        k_mutex_unlock(&brightness_update_lock);
        return rc;
    }
    default:
        return -EINVAL;
    }
}

ZMK_LISTENER(prospector_als_brightness, als_brightness_activity_listener);
ZMK_SUBSCRIPTION(prospector_als_brightness, zmk_activity_state_changed);

K_THREAD_DEFINE(als_tid, 1024, als_thread, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0,
                0);

#else

static int fixed_brightness_activity_listener(const zmk_event_t *eh) {
    struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);

    if (ev == NULL) {
        return -ENOTSUP;
    }

    switch (ev->state) {
    case ZMK_ACTIVITY_ACTIVE: {
        k_mutex_lock(&brightness_update_lock, K_FOREVER);
        k_mutex_lock(&brightness_lock, K_FOREVER);
        backlight_active = true;
        uint8_t restore_brightness = target_brightness;
        uint32_t sequence = ++feedback_sequence;
        k_mutex_unlock(&brightness_lock);
        prospector_brightness_toast_request(sequence, restore_brightness, false, false);
        int rc = bl_fade(0, restore_brightness);
        k_mutex_unlock(&brightness_update_lock);
        return rc;
    }
    case ZMK_ACTIVITY_IDLE:
    case ZMK_ACTIVITY_SLEEP: {
        k_mutex_lock(&brightness_update_lock, K_FOREVER);
        k_mutex_lock(&brightness_lock, K_FOREVER);
        uint8_t source_brightness = displayed_brightness;
        backlight_active = false;
        uint32_t sequence = ++feedback_sequence;
        k_mutex_unlock(&brightness_lock);

        prospector_brightness_toast_request(sequence, 0, false, false);
        int rc = bl_fade(source_brightness, 0);
        k_mutex_unlock(&brightness_update_lock);
        return rc;
    }
    default:
        return -EINVAL;
    }
}

ZMK_LISTENER(prospector_fixed_brightness, fixed_brightness_activity_listener);
ZMK_SUBSCRIPTION(prospector_fixed_brightness, zmk_activity_state_changed);

static int init_fixed_brightness(void) {
    return set_backlight_brightness(CONFIG_PROSPECTOR_FIXED_BRIGHTNESS);
}

SYS_INIT(init_fixed_brightness, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif
