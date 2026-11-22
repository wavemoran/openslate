// Host stub for esp_app_get_description() (the version string).
#pragma once

typedef struct {
    const char *version;
} esp_app_desc_t;

static inline const esp_app_desc_t *esp_app_get_description(void)
{
    static const esp_app_desc_t desc = { "0.1.0" };
    return &desc;
}
