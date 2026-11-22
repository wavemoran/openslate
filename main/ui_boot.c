#include "ui_boot.h"

#include "logo.h"
#include "ui_theme.h"

// 13 px text with 0.2 em tracking, 16 px above the bottom edge.
#define BOOT_LABEL_TRACKING 3   // 0.2 * 13 = 2.6 px
#define BOOT_LABEL_BOTTOM   16

void ui_boot_show(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(screen, false);

    lv_obj_t *logo = logo_create(screen, LOGO_WIDTH_BOOT);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, "OPENSLATE \xC2\xB7 v0.1");   // U+00B7
    lv_obj_set_style_text_font(label, &slate_font_13, 0);
    lv_obj_set_style_text_color(label, UI_COLOR_MUTED, 0);
    lv_obj_set_style_text_letter_space(label, BOOT_LABEL_TRACKING, 0);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -BOOT_LABEL_BOTTOM + 1);
}
