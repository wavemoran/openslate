// Text fitting for names (SPEC section 4, owner decision 2026-12-19): measuring,
// choosing the font for a size, and cutting a name with "..." (U+2026). The
// decisions themselves (which size, how many characters) are slate_core's.
#include <stdio.h>
#include <string.h>

#include "slate_layout.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define ELLIPSIS "\xE2\x80\xA6"   // U+2026, in the 13 px font

int32_t ui_text_width(const lv_font_t *font, const char *text)
{
    lv_point_t size = { 0, 0 };
    if (text[0]) {
        lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    }
    return size.x;
}

int32_t ui_battery_width_1p(uint8_t mode)
{
    if (mode == SLATE_BATTERY_DISPLAY_OFF) {
        return 0;
    }
    int32_t w = UI_BATTERY_GLYPH_W_1P;
    if (mode == SLATE_BATTERY_DISPLAY_ICON_PERCENT) {
        w += UI_BATTERY_GAP_1P + ui_text_width(&slate_font_13, "100%");
    }
    return w;
}

void ui_name_render(ui_name_text_t *out, const char *name, const char *suffix, slate_name_size_t size,
                    const lv_font_t *big, const lv_font_t *mid, int32_t avail, bool keep_tail)
{
    out->size = size;
    out->font = size == SLATE_NAME_SIZE_BIG && big ? big
              : size == SLATE_NAME_SIZE_MID && mid ? mid
              : size == SLATE_NAME_SIZE_17 ? &slate_font_17 : &slate_font_13;
    if (size != SLATE_NAME_SIZE_13_CUT) {
        snprintf(out->text, sizeof(out->text), "%s%s", name, suffix);
        return;
    }
    const size_t n = strlen(name);
    int16_t kept[SLATE_NAME_MAX + 1];
    char part[SLATE_NAME_MAX + UI_NAME_SUFFIX_MAX + 1];
    for (size_t k = 0; k <= n && k <= SLATE_NAME_MAX; k++) {
        snprintf(part, sizeof(part), "%.*s%s", (int)k, keep_tail ? name + n - k : name, suffix);
        kept[k] = (int16_t)ui_text_width(out->font, part);
    }
    const uint8_t keep = slate_name_keep(kept, (uint8_t)(n > SLATE_NAME_MAX ? SLATE_NAME_MAX : n),
                                         (int16_t)ui_text_width(out->font, ELLIPSIS), (int16_t)avail);
    if (keep_tail) {
        snprintf(out->text, sizeof(out->text), ELLIPSIS "%s%s", name + n - keep, suffix);
    } else {
        snprintf(out->text, sizeof(out->text), "%.*s" ELLIPSIS "%s", (int)keep, name, suffix);
    }
}

void ui_name_fit(ui_name_text_t *out, const char *name, const char *suffix, int32_t avail, bool keep_tail)
{
    char whole[SLATE_NAME_MAX + UI_NAME_SUFFIX_MAX + 1];
    snprintf(whole, sizeof(whole), "%s%s", name, suffix);
    const slate_name_size_t size = slate_name_size((int16_t)avail, 0, 0, (int16_t)ui_text_width(&slate_font_17, whole),
                                                   (int16_t)ui_text_width(&slate_font_13, whole));
    ui_name_render(out, name, suffix, size, NULL, NULL, avail, keep_tail);
}
