#include "charge_mode.h"
#include "counter.h"
#include "display.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "orientation.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "power.h"
#include "power_stats.h"
#include "storage.h"
#include "ui.h"
#include "ui_boot.h"

#define BOOT_BRIGHTNESS 60   // percent
#define BOOT_SCREEN_MS  1200

static const char *TAG = "openslate";

void app_main(void)
{
    charge_mode_take_request();   // first: clears the one-shot request, whatever happens next
    ESP_LOGI(TAG, "OpenSlate %s", esp_app_get_description()->version);

    lv_indev_t *touch[DISPLAY_TOUCH_COUNT];
    display_init(touch);
    display_set_rotation(BOARD_LANDSCAPE_ROTATION);   // the boot screen is landscape

    // USB switched a switched-off board on: charge, do not start the game. A
    // press of PWR (or VBUS back after a failed power-off) comes back here.
    if (charge_mode_enter()) {
        charge_mode_run();
    }

    lvgl_port_lock(0);
    ui_boot_show();
    display_flush_now();          // the first frame is on the panel before the light comes on
    lvgl_port_unlock();

    display_set_brightness(BOOT_BRIGHTNESS);

    vTaskDelay(pdMS_TO_TICKS(BOOT_SCREEN_MS));

    storage_init();
    counter_init();
    display_set_brightness(counter_settings()->brightness);   // the saved level replaces the boot one
    lvgl_port_lock(0);
    ui_set_brightness_fn(display_set_brightness);
    ui_start(touch, display_set_rotation);   // turns the display for the player count
    lvgl_port_unlock();
    power_start();
    power_stats_start();   // development only: compiled out unless CONFIG_OPENSLATE_POWER_STATS
    power_sleep_enable();   // last: the pins, the PMIC and the UI are ready
}
