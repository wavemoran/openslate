#include "power.h"

#include "esp_log.h"
#include "counter.h"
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

void power_prepare_off(void)
{
    // TODO(device): the real AXP2101 sequence goes around this: stop the
    // polling task, flush, then let the PMIC cut power (or write its off bit).
    // The flush writes on this task, so the data is in flash on return.
    if (lvgl_port_lock(LVGL_LOCK_MS)) {
        counter_flush(lv_tick_get());
        lvgl_port_unlock();
    }
}

void power_hold_progress(float progress)
{
    static bool s_holding;
    if (progress > 0 && !s_holding) {
        // The hold just began. The PMIC cuts power on its own timer after a few
        // seconds, so save now rather than at the end of the hold. Only unsaved
        // changes (and a running timer) are written, so a cancelled hold costs little.
        power_prepare_off();
    }
    s_holding = progress > 0;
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
