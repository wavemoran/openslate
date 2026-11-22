#include "power.h"

#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "ui.h"

#define LVGL_LOCK_MS 100

static const char *TAG = "power";

void power_start(void)
{
    // TODO(device): create the AXP2101 polling task here (see power.h).
    ESP_LOGI(TAG, "power key polling not implemented yet");
}

static void back_async(void *arg)
{
    (void)arg;
    ui_back();   // nothing open: the short press does nothing else yet
}

void power_short_press(void)
{
    if (lvgl_port_lock(LVGL_LOCK_MS)) {
        lv_async_call(back_async, NULL);
        lvgl_port_unlock();
    }
}

void power_hold_progress(float progress)
{
    if (lvgl_port_lock(LVGL_LOCK_MS)) {
        if (progress > 0) {
            ui_power_off_show(progress);
        } else {
            ui_power_off_hide();
        }
        lvgl_port_unlock();
    }
}

void power_charging_screen(bool show, int percent, bool charging)
{
    if (lvgl_port_lock(LVGL_LOCK_MS)) {
        if (show) {
            ui_charging_show(percent, charging);
        } else {
            ui_charging_hide();
        }
        lvgl_port_unlock();
    }
}
