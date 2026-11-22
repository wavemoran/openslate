#include "display.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "ui_boot.h"

#define BOOT_BRIGHTNESS 60   // percent

static const char *TAG = "openslate";

void app_main(void)
{
    ESP_LOGI(TAG, "OpenSlate %s", esp_app_get_description()->version);

    display_init();
    display_set_rotation(true);   // the boot screen is landscape

    lvgl_port_lock(0);
    ui_boot_show();
    display_flush_now();          // the first frame is on the panel before the light comes on
    lvgl_port_unlock();

    display_set_brightness(BOOT_BRIGHTNESS);
}
