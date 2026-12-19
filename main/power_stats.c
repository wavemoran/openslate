#include "power_stats.h"

#if CONFIG_OPENSLATE_POWER_STATS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_pm.h"
#include "ui_theme.h"

static const char *TAG = "power_stats";

#define UPDATE_MS    5000
#define LABEL_BOTTOM (-4)

static lv_obj_t *s_label;
static long long s_prev_boot_us;
static long long s_prev_sleep_us;

// esp_pm_dump_locks prints the profiling data only to a stream, so capture it
// and read two lines:
//   Time since boot up: 12345678 us
//   SLEEP     40 M       1234567     45%      (mode, CPU MHz, time in us, percent)
static bool read_stats(long long *boot_us, long long *sleep_us)
{
    char *text = NULL;
    size_t size = 0;
    FILE *f = open_memstream(&text, &size);
    if (!f) {
        return false;
    }
    esp_pm_dump_locks(f);
    fclose(f);

    bool have_boot = false, have_sleep = false;
    char *save = NULL;
    for (char *line = strtok_r(text, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char mode[16];
        unsigned mhz;
        long long us;
        if (sscanf(line, "Time since boot up: %lld", &us) == 1) {
            *boot_us = us;
            have_boot = true;
        // The frequency is printed padded ("40 M", "240M"); " M" matches both.
        } else if (sscanf(line, "%15s %u M %lld", mode, &mhz, &us) == 3 && strcmp(mode, "SLEEP") == 0) {
            *sleep_us = us;
            have_sleep = true;
        }
    }
    free(text);
    return have_boot && have_sleep && *boot_us > 0;
}

static void update(lv_timer_t *timer)
{
    (void)timer;
    long long boot_us, sleep_us;
    if (!read_stats(&boot_us, &sleep_us)) {
        ESP_LOGW(TAG, "could not read the power stats");
        return;
    }
    const long long d_boot = boot_us - s_prev_boot_us;
    const long long d_sleep = sleep_us - s_prev_sleep_us;
    s_prev_boot_us = boot_us;
    s_prev_sleep_us = sleep_us;
    const int recent = d_boot > 0 ? (int)(d_sleep * 100 / d_boot) : 0;
    const int total = (int)(sleep_us * 100 / boot_us);
    lv_label_set_text_fmt(s_label, "sleep %d%%  boot %d%%", recent, total);
    ESP_LOGI(TAG, "light sleep %d%% in the last %lld ms, %d%% since boot", recent, d_boot / 1000, total);
}

void power_stats_start(void)
{
    lvgl_port_lock(0);
    s_label = lv_label_create(lv_layer_top());
    lv_obj_remove_flag(s_label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(s_label, &slate_font_13, 0);
    lv_obj_set_style_text_color(s_label, UI_COLOR_MUTED, 0);
    lv_obj_set_style_bg_color(s_label, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(s_label, LV_OPA_COVER, 0);
    lv_label_set_text(s_label, "sleep --%");
    lv_obj_align(s_label, LV_ALIGN_BOTTOM_MID, 0, LABEL_BOTTOM);
    lv_timer_create(update, UPDATE_MS, NULL);
    lvgl_port_unlock();
}

#endif  // CONFIG_OPENSLATE_POWER_STATS
