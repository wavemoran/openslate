#include "charge_mode.h"

#include "display.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "orientation.h"
#include "pmic.h"
#include "power.h"
#include "slate_charge_mode.h"
#include "ui.h"

#define VBUS_MS     1000    // VBUS is read this often
#define STATUS_MS   10000   // percent and charging are read this often
#define SHOW_LOCK_MS 100    // an update may be dropped: the next one shows it

static const char *TAG = "charge";

static slate_charge_mode_t s_mode;
static pmic_battery_t s_batt;   // the last good reading

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static bool due(uint32_t now, uint32_t at)
{
    return (int32_t)(now - at) >= 0;
}

// The one-shot request that the power-off path leaves for the next start
// (switching off while USB is plugged in). RTC_NOINIT memory survives a software
// restart; a second, inverted word guards against garbage after a power loss.
#define RESTART_MAGIC 0x43484731u
static RTC_NOINIT_ATTR uint32_t s_magic;
static RTC_NOINIT_ATTR uint32_t s_magic_inv;
static bool s_requested;   // this start follows a request (software restart and the magic)

#define READ_TRIES    3
#define READ_GAP_MS   50
#define OFF_TRIES     3
#define OFF_WAIT_MS   500
#define RECHECK_MS    100

void charge_mode_take_request(void)
{
    s_requested = esp_reset_reason() == ESP_RST_SW && s_magic == RESTART_MAGIC && s_magic_inv == ~RESTART_MAGIC;
    s_magic = 0;   // one shot: a crash or a loop can never repeat it
    s_magic_inv = 0;
}

bool charge_mode_off_restart(void)
{
    pmic_battery_t b = { 0 };
    const bool ok = pmic_read_battery(&b) == ESP_OK;
    if (!slate_charge_mode_off_restarts(ok, ok && b.usb, ok && b.present, ok ? b.percent : -1)) {
        return false;   // on battery, or in doubt: the real power-off
    }
    ESP_LOGI(TAG, "USB is plugged in: restarting into charging mode instead of powering off");
    s_magic = RESTART_MAGIC;
    s_magic_inv = ~RESTART_MAGIC;
    // The backlight duty is 0 already (the screen went dark at HOLD_DONE). During
    // the restart the LEDC output stops and GPIO6 is a floating input until
    // display_init sets it up again: see docs/hardware.md.
    esp_restart();
}

// A requested charging start found USB gone: switch off for real. Returns only
// if the board stays on (then the game starts normally). Backlight is off.
static void power_off_at_start(void)
{
    vTaskDelay(pdMS_TO_TICKS(RECHECK_MS));
    pmic_battery_t b = { 0 };
    if (pmic_read_battery(&b) != ESP_OK || b.usb) {
        return;   // not sure, or USB is back: no power-off
    }
    ESP_LOGI(TAG, "USB was unplugged during the restart: powering off");
    for (int i = 0; i < OFF_TRIES; i++) {
        if (pmic_power_off() == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(OFF_WAIT_MS));
        } else {
            vTaskDelay(pdMS_TO_TICKS(READ_GAP_MS));
        }
    }
    ESP_LOGE(TAG, "the board did not power off; starting normally");
}

bool charge_mode_enter(void)
{
    const bool requested = s_requested;
    slate_charge_start_t in = { .power_on_reset = esp_reset_reason() == ESP_RST_POWERON,
                                .restart_requested = requested, .percent = -1 };
    if (!in.power_on_reset && !requested) {
        return false;   // flashing, a crash or any other reset: start the game, leave the PMIC alone
    }
    in.pmic_ok = pmic_init(display_i2c_bus()) == ESP_OK;
    for (int i = 0; in.pmic_ok && i < (requested ? READ_TRIES : 1) && !in.battery_ok; i++) {
        if (i > 0) {
            vTaskDelay(pdMS_TO_TICKS(READ_GAP_MS));
        }
        in.source_ok = pmic_power_on_source(&in.source) == ESP_OK;
        in.battery_ok = pmic_read_battery(&s_batt) == ESP_OK;
        in.vbus_good = s_batt.usb;
        in.battery_present = s_batt.present;
        in.percent = s_batt.percent;
    }
    ESP_LOGI(TAG, "%s: pmic %d, source 0x%02X (read %d), battery read %d, vbus %d, present %d, %d%%",
             requested ? "switch-off restart" : "power-on reset", in.pmic_ok, in.source, in.source_ok,
             in.battery_ok, in.vbus_good, in.battery_present, in.percent);
    const slate_charge_start_decision_t decision = slate_charge_mode_decide(&in);
    if (decision == SLATE_CHARGE_START_POWER_OFF) {
        power_off_at_start();
    }
    if (decision != SLATE_CHARGE_START_CHARGING) {
        return false;
    }

    slate_charge_mode_init(&s_mode);
    // The counter UI does not exist yet: the charging screen needs the rotation
    // callback, and the backlight stays off until the first frame is out.
    ui_set_rotate_fn(display_set_rotation, BOARD_LANDSCAPE_ROTATION);
    lvgl_port_lock(0);
    ui_charging_show(s_batt.percent, s_batt.charging);
    display_flush_now();
    lvgl_port_unlock();
    display_set_brightness(UI_CHARGING_BRIGHTNESS);
    ESP_LOGI(TAG, "charging mode: PWR starts the game, unplugging switches off");
    return true;
}

static void refresh_status(void)
{
    pmic_battery_t b;
    if (pmic_read_battery(&b) != ESP_OK || !b.present || b.percent < 0) {
        return;   // keep what the screen shows
    }
    s_batt = b;
    if (lvgl_port_lock(SHOW_LOCK_MS)) {
        ui_charging_show(b.percent, b.charging);
        lvgl_port_unlock();
    }
}

// The decision to switch off was made: write it, and schedule the retry.
// Never while the key is down (the board could turn straight back on).
static void power_off_now(bool key_down)
{
    if (key_down) {
        return;
    }
    const esp_err_t err = pmic_power_off();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "power-off write failed: %s", esp_err_to_name(err));
    }
    slate_charge_mode_off_attempted(&s_mode, now_ms());
}

void charge_mode_run(void)
{
    power_sleep_enable();
    bool pressed = false;
    uint32_t next_vbus_ms = now_ms() + VBUS_MS;
    uint32_t next_status_ms = now_ms() + STATUS_MS;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(slate_power_key_poll_ms(&s_mode.key, pressed, false)));
        const uint32_t now = now_ms();
        slate_charge_event_t ev = SLATE_CHARGE_EVENT_NONE;
        if (power_read_key(&pressed)) {
            ev = slate_charge_mode_key(&s_mode, pressed, now);
        }
        if (ev == SLATE_CHARGE_EVENT_NONE && due(now, next_vbus_ms)) {
            next_vbus_ms = now + VBUS_MS;
            bool good = false;
            const bool ok = pmic_vbus_good(&good) == ESP_OK;
            ev = slate_charge_mode_vbus(&s_mode, ok, good, now);
            if (ev == SLATE_CHARGE_EVENT_POWER_OFF) {
                power_off_now(pressed);
                ev = SLATE_CHARGE_EVENT_NONE;
            }
        }
        if (ev == SLATE_CHARGE_EVENT_START) {
            break;
        }
        if (due(now, next_status_ms)) {
            next_status_ms = now + STATUS_MS;
            refresh_status();
        }
    }
    ESP_LOGI(TAG, "leaving charging mode: normal start");
    display_set_brightness(0);   // dark until the boot screen is on the panel
    lvgl_port_lock(0);
    ui_charging_hide();
    lvgl_port_unlock();
}
