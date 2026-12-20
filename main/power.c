#include "power.h"

#include <math.h>

#include "battery.h"
#include "board.h"
#include "charge_mode.h"
#include "counter.h"
#include "display.h"
#include "esp_io_expander.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pmic.h"
#include "slate_auto_off.h"
#include "slate_power_key.h"
#include "slate_timer.h"
#include "ui.h"

#define SHOW_LOCK_MS    20    // the ring may be dropped: the next update shows it
#define CHECK_LOCK_MS   20    // auto-off reads the settings: skip the check when the UI is busy
#define SAVE_LOCK_MS    1000  // a hung UI must not stop the device from switching off

// The key is read every SLATE_POWER_KEY_POLL_*_MS (slate_power_key.h): 50 ms
// when idle, 20 ms as soon as a sample differs or a press is in progress, and
// 100 ms while a finger is down and the key is up. The key poll shares the I2C
// bus with the touch controller and garbles its reads: measured with a finger
// held (2026-12-19), 187 of 630 reads garbled with a 20 ms poll, 16 of 509
// without it. A press is still seen within the slow time, then the 20 ms poll
// confirms and times it (from the first sample).
#define AUTO_OFF_CHECK_MS 1000 // auto-off is checked this often, when the key is idle and no finger is down
#define BATTERY_MS      10000 // the battery is read this often, when the bus is idle
#define RING_MS         40    // the ring is redrawn this often at most
#define OFF_TRIES       3
#define OFF_WAIT_MS     500   // the board should be off this long after the write
#define OFF_RETRY_MS    100   // pause after a failed write

#define PM_MAX_MHZ      240   // while anything runs
#define PM_MIN_MHZ      40    // idle, between light sleeps (the crystal)
#define TASK_STACK      8192  // it builds the power-off screen and writes NVS; same as the LVGL task
#define TASK_PRIORITY   3     // below the LVGL task (4)

_Static_assert(pdMS_TO_TICKS(SLATE_POWER_KEY_POLL_FAST_MS) > 0, "the tick rate is too low for the key poll");

static const char *TAG = "power";

// Read the key level. On failure it returns false and keeps the old level:
// the caller must not feed a guess.
bool power_read_key(bool *pressed)
{
    static bool s_failing;
    uint32_t level = 0;
    const esp_err_t err = esp_io_expander_get_level(display_io_expander(), 1u << BOARD_EXIO_POWER_KEY, &level);
    if (err != ESP_OK) {
        if (!s_failing) {
            ESP_LOGW(TAG, "cannot read the power key: %s", esp_err_to_name(err));
        }
        s_failing = true;
        return false;
    }
    s_failing = false;
    *pressed = (level & (1u << BOARD_EXIO_POWER_KEY)) != 0;
    return true;
}

// The key is up and the hold is done (or auto-off is due). Cut power. This only
// returns if the board is still running, so give up cleanly: light the screen
// again. With USB plugged in it restarts into charging mode instead of cutting
// power (charge_mode.h). The hide call is harmless when no power-off screen is showing
// (auto-off).
static void power_off_or_recover(void)
{
    // Plugged in: restart into the charging screen instead (does not return).
    // On battery or in doubt it returns false and the power goes off here.
    (void)charge_mode_off_restart();
    for (int i = 0; i < OFF_TRIES; i++) {
        const esp_err_t err = pmic_power_off();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "power-off write failed: %s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(OFF_RETRY_MS));
        } else {
            vTaskDelay(pdMS_TO_TICKS(OFF_WAIT_MS));   // power should go within this time
        }
    }
    ESP_LOGE(TAG, "the board did not power off; going on");
    // Back to the game first (the light is off, the panel still shows the
    // power-off screen), then light it once the game frame is on the panel.
    power_hold_progress(0);
    display_show_first_frame(counter_settings()->brightness);
}

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

// Read the auto-off setting and whether the timer runs, on the LVGL task's data.
// False if the UI is busy: skip this check.
static bool read_auto_off_inputs(bool *enabled, uint8_t *minutes, bool *timer_running)
{
    if (!lvgl_port_lock(CHECK_LOCK_MS)) {
        return false;
    }
    *enabled = counter_settings()->auto_off_enabled;
    *minutes = counter_settings()->auto_off_minutes;
    *timer_running = slate_timer_running(counter_timer());   // true in overtime too
    lvgl_port_unlock();
    return true;
}

// Once a second. A touch (also a quick tap between polls) or a key press is
// activity; a running timer holds the board on. When it is time, save, turn the
// screen off and cut power, like a hold of the key that is let go.
static void auto_off_step(slate_auto_off_t *idle, uint32_t now)
{
    bool enabled, timer_running;
    uint8_t minutes;
    if (!read_auto_off_inputs(&enabled, &minutes, &timer_running) ||
        !slate_auto_off_check(idle, enabled, minutes, timer_running, now)) {
        return;
    }
    // A tap at the last moment is not lost: look again before switching off.
    slate_auto_off_note_activity(idle, display_last_touch_ms());
    if (display_touch_active() || !slate_auto_off_check(idle, enabled, minutes, timer_running, now)) {
        return;
    }
    ESP_LOGI(TAG, "auto-off: idle for %u min, switching off", (unsigned)minutes);
    power_prepare_off();
    display_set_brightness(0);
    power_off_or_recover();   // returns only if it failed
    slate_auto_off_note_activity(idle, now_ms());   // do not retry every second
}

// Read the PMIC fuel gauge into battery.c. Silent: a failure only ages the old value.
static void read_battery(void)
{
    pmic_battery_t b;
    if (pmic_read_battery(&b) == ESP_OK) {
        battery_update(b.percent, b.charging);
    } else {
        battery_update_failed();
    }
}

static void power_task(void *arg)
{
    (void)arg;
    slate_power_key_config_t cfg;
    slate_power_key_config_defaults(&cfg);
    slate_power_key_t key;
    slate_power_key_init(&key, &cfg);

    bool have_level = false;
    bool pressed = false;
    bool ring_started = false;
    uint32_t last_ring_ms = 0;
    uint32_t next_battery_ms = now_ms() + BATTERY_MS;   // power_start did the first read
    slate_auto_off_t idle;
    slate_auto_off_init(&idle, now_ms());
    uint32_t next_auto_off_ms = now_ms() + AUTO_OFF_CHECK_MS;

    for (;;) {
        // Not vTaskDelayUntil: after a slow save it would catch up with a burst of
        // reads, and the debounce needs them spaced out.
        // Slow down only while the key is up and no press is being judged (or
        // its release confirmed); the next wait is fast again at the first
        // sample that differs.
        vTaskDelay(pdMS_TO_TICKS(slate_power_key_poll_ms(&key, pressed, display_touch_active())));
        if (power_read_key(&pressed)) {
            have_level = true;
        }
        if (!have_level) {
            continue;
        }
        const uint32_t now = now_ms();
        // Battery reads share the I2C bus with the touch controller: wait until
        // no finger is down and no key press is being judged.
        if ((int32_t)(now - next_battery_ms) >= 0 && !pressed && key.state == SLATE_POWER_KEY_STATE_IDLE &&
            !key.pending && !display_touch_active()) {
            read_battery();
            next_battery_ms = now_ms() + BATTERY_MS;
        }
        if (pressed) {
            slate_auto_off_note_activity(&idle, now);
        }
        slate_auto_off_note_activity(&idle, display_last_touch_ms());
        if ((int32_t)(now - next_auto_off_ms) >= 0 && !pressed && key.state == SLATE_POWER_KEY_STATE_IDLE &&
            !key.pending && !display_touch_active()) {
            next_auto_off_ms = now + AUTO_OFF_CHECK_MS;
            auto_off_step(&idle, now);
        }
        const slate_power_key_event_t ev = slate_power_key_feed(&key, pressed, now);
        switch (ev.type) {
        case SLATE_POWER_KEY_SHORT_PRESS:
            power_short_press();
            break;
        case SLATE_POWER_KEY_HOLD:
            if (!ring_started || now - last_ring_ms >= RING_MS) {
                ring_started = true;
                last_ring_ms = now;
                // 0 would mean "hide", so never pass exactly 0.
                power_hold_progress(fmaxf(ev.progress, 0.001f));
            }
            break;
        case SLATE_POWER_KEY_CANCEL:
            ring_started = false;
            power_hold_progress(0);
            break;
        case SLATE_POWER_KEY_HOLD_DONE:
            power_hold_progress(1);
            power_prepare_off();
            display_set_brightness(0);   // dark means it is done: let go
            break;
        case SLATE_POWER_KEY_RELEASED_AFTER_DONE:
            power_off_or_recover();      // returns only if it failed
            ring_started = false;
            slate_power_key_init(&key, &cfg);
            have_level = false;
            break;
        case SLATE_POWER_KEY_NONE:
            break;
        }
    }
}

void power_start(void)
{
    const esp_err_t err = pmic_init(display_i2c_bus());
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PMIC not available (%s): the device cannot switch itself off", esp_err_to_name(err));
    }
    read_battery();   // before the task, so the first reading is not 10 s away
    if (xTaskCreate(power_task, "power", TASK_STACK, NULL, TASK_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "cannot start the power key task");
    }
}

// By default light sleep isolates every pad (CONFIG_PM_SLP_DISABLE_GPIO). The
// pins this board drives must keep their normal state instead: the panel has
// to see a steady CS and no clock garbage on SCLK and D0-D3, and the I2C lines
// must stay high. The flash and PSRAM pins are not touched (the IDF manages
// them). BOOT (GPIO0) is not used by the firmware, so it is left alone.
static void keep_pins_in_sleep(void)
{
    static const gpio_num_t pins[] = {
        BOARD_PIN_LCD_CS, BOARD_PIN_LCD_SCLK,
        BOARD_PIN_LCD_D0, BOARD_PIN_LCD_D1, BOARD_PIN_LCD_D2, BOARD_PIN_LCD_D3,
        BOARD_PIN_I2C_SDA, BOARD_PIN_I2C_SCL,
        BOARD_PIN_BACKLIGHT,
    };
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
        const esp_err_t err = gpio_sleep_sel_dis(pins[i]);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "GPIO%d: cannot keep it active in sleep (%s)", (int)pins[i], esp_err_to_name(err));
        }
    }
}

void power_sleep_enable(void)
{
    static bool s_enabled;
    if (s_enabled) {
        return;   // charging mode turned it on already
    }
    keep_pins_in_sleep();
    const esp_pm_config_t cfg = {
        .max_freq_mhz = PM_MAX_MHZ,
        .min_freq_mhz = PM_MIN_MHZ,
        .light_sleep_enable = true,
    };
    const esp_err_t err = esp_pm_configure(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "cannot enable frequency scaling and light sleep (%s); going on without", esp_err_to_name(err));
    } else {
        s_enabled = true;
    }
}

static void back_async(void *arg)
{
    (void)arg;
    ui_back();   // nothing open: the short press does nothing else yet
}

void power_short_press(void)
{
    // Never dropped: wait for the lock.
    lvgl_port_lock(0);
    lv_async_call(back_async, NULL);
    lvgl_port_unlock();
}

void power_prepare_off(void)
{
    // The flush writes on this task, so the data is in flash on return.
    if (lvgl_port_lock(SAVE_LOCK_MS)) {
        counter_flush(lv_tick_get());
        lvgl_port_unlock();
    } else {
        ESP_LOGW(TAG, "the UI is busy: not saving before power off");
    }
}

void power_hold_progress(float progress)
{
    static bool s_holding;
    if (progress > 0) {
        if (!s_holding) {
            // The hold just began. Save now rather than at the end of the hold,
            // so a cancelled hold costs little (only unsaved changes are written).
            s_holding = true;
            power_prepare_off();
        }
        // Showing may be dropped when the UI is busy; the next update shows it.
        if (lvgl_port_lock(SHOW_LOCK_MS)) {
            ui_power_off_show(progress);
            lvgl_port_unlock();
        }
    } else {
        s_holding = false;
        // Hiding is never dropped: wait for the lock.
        lvgl_port_lock(0);
        ui_power_off_hide();
        lvgl_port_unlock();
    }
}
