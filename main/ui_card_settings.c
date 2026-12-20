// Settings card (SPEC section 7, card 14): a 2 x 3 grid in landscape, one
// column in portrait (five cells, 443 px tall, so it fits 480 without scrolling).
#include <stdio.h>
#include <string.h>

#include "counter.h"
#include "esp_app_desc.h"
#include "logo.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

static ui_stepper_t s_brightness;
static ui_stepper_t s_auto_off;
static ui_segment_t s_battery;
static ui_segment_t s_names;
static ui_segment_t s_facing;

// Write one settings change.
static void store(const slate_settings_t *settings)
{
    counter_set_settings(settings, lv_tick_get());
}

static void show_brightness(void)
{
    char text[8];
    snprintf(text, sizeof(text), "%u%%", counter_settings()->brightness);
    ui_stepper_set_value(&s_brightness, text);
}

static void show_auto_off(void)
{
    char text[16];
    if (counter_settings()->auto_off_enabled) {
        snprintf(text, sizeof(text), "%u min", counter_settings()->auto_off_minutes);
    } else {
        snprintf(text, sizeof(text), "Off");
    }
    ui_stepper_set_value(&s_auto_off, text);
}

static void brightness_cb(ui_stepper_t *stepper, int dir)
{
    (void)stepper;
    slate_settings_t settings = *counter_settings();
    settings.brightness = slate_settings_step_brightness(settings.brightness, dir);
    store(&settings);
    ui_apply_brightness(settings.brightness);   // live
    show_brightness();
}

// Auto-off steps through Off, 1, 2, 5 ... 90 min and rolls over at both ends
// (slate_settings_step_auto_off).
static void auto_off_cb(ui_stepper_t *stepper, int dir)
{
    (void)stepper;
    slate_settings_t settings = *counter_settings();
    slate_settings_step_auto_off(&settings, dir);
    store(&settings);
    show_auto_off();
}

static void battery_cb(ui_segment_t *segment, int index)
{
    slate_settings_t settings = *counter_settings();
    settings.battery_display = (uint8_t)index;   // slate_battery_display_t order
    store(&settings);
    ui_segment_select(segment, index);
}

// Names on the counter boards: On (index 0) or Off. Cards and History keep names.
static void names_cb(ui_segment_t *segment, int index)
{
    slate_settings_t settings = *counter_settings();
    settings.names_shown = index == 0;
    store(&settings);
    ui_segment_select(segment, index);
}

// 2P facing: Opposite (index 0, each panel faces its own player) or Same way (both upright for
// P1). Takes effect when the card closes and the board is rebuilt; no score, timer or history changes.
static void facing_cb(ui_segment_t *segment, int index)
{
    slate_settings_t settings = *counter_settings();
    settings.facing_2p = (uint8_t)index;   // slate_facing_t order
    store(&settings);
    ui_segment_select(segment, index);
}

// A cell: its label over the control row.
static lv_obj_t *cell(lv_obj_t *grid, const char *title, int32_t w)
{
    lv_obj_t *c = ui_flex(grid, false, 6);
    lv_obj_set_width(c, w);
    lv_obj_t *label = ui_label(c, title, &slate_font_13, UI_COLOR_MUTED);
    lv_obj_set_height(label, 15);   // the design's 13 px line box
    return c;
}

static void about(lv_obj_t *c)
{
    lv_obj_t *row = ui_flex(c, true, 10);
    lv_obj_set_size(row, LV_PCT(100), 44);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    logo_create(row, 24);
    ui_label(row, "OpenSlate", &slate_font_17, UI_COLOR_BONE);
    const char *version = esp_app_get_description()->version;
    char text[32];
    snprintf(text, sizeof(text), version[0] == 'v' ? "%s" : "v%s", version);
    ui_label(row, text, &slate_font_13, UI_COLOR_MUTED);
}

static void build(ui_card_ctx_t *card)
{
    static const char *const battery[3] = { "Off", "Icon", "Icon + %" };
    static const char *const names[2] = { "On", "Off" };
    static const char *const facing[2] = { "Opposite", "Same way" };
    const ui_stepper_cfg_t step = {
        .minus_text = UI_MINUS, .plus_text = "+", .btn_w = 52, .btn_h = 44,
        .btn_font = &slate_font_17, .value_font = &slate_font_17,
    };
    const slate_settings_t *settings = counter_settings();

    lv_obj_t *col = ui_card_column(card, 10);
    ui_card_header(card, col, "Settings");
    // Portrait: one column that fits (no scrolling). If a later cell makes it
    // taller than the screen, the column scrolls vertically.
    lv_obj_set_scrollbar_mode(col, LV_SCROLLBAR_MODE_OFF);
    if (card->portrait) {
        lv_obj_set_scrollable(col, true);
        lv_obj_set_scroll_dir(col, LV_DIR_VER);
    }

    const int32_t cell_w = card->portrait ? card->w - 28 : (card->w - 32 - 20) / 2;
    lv_obj_t *grid = ui_flex(col, true, 20);
    lv_obj_set_width(grid, LV_PCT(100));
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(grid, 12, 0);

    lv_obj_t *c = cell(grid, "Brightness", cell_w);
    ui_stepper_create(&s_brightness, c, &(ui_stepper_cfg_t){ .minus_text = step.minus_text, .plus_text = step.plus_text,
                      .btn_w = step.btn_w, .btn_h = step.btn_h, .btn_font = step.btn_font,
                      .value_font = step.value_font, .cb = brightness_cb });
    show_brightness();

    c = cell(grid, "Auto-off", cell_w);
    ui_stepper_create(&s_auto_off, c, &(ui_stepper_cfg_t){ .minus_text = step.minus_text, .plus_text = step.plus_text,
                      .btn_w = step.btn_w, .btn_h = step.btn_h, .btn_font = step.btn_font,
                      .value_font = step.value_font, .cb = auto_off_cb });
    show_auto_off();

    c = cell(grid, "Battery", cell_w);
    ui_segment_create(&s_battery, c, battery, 3, &slate_font_13, 44, 6, battery_cb, NULL);
    ui_segment_select(&s_battery, settings->battery_display);

    // The fourth and fifth cells (landscape: right of Battery, then the left of the last
    // row; portrait: side by side in one row, 96 and 176 px, to keep the column on screen).
    c = cell(grid, "Names", card->portrait ? 96 : cell_w);
    ui_segment_create(&s_names, c, names, 2, &slate_font_13, 44, 6, names_cb, NULL);
    ui_segment_select(&s_names, settings->names_shown ? 0 : 1);

    c = cell(grid, "2P facing", card->portrait ? cell_w - 96 - 20 : cell_w);
    ui_segment_create(&s_facing, c, facing, 2, &slate_font_13, 44, 6, facing_cb, NULL);
    ui_segment_select(&s_facing, settings->facing_2p == SLATE_FACING_SAME ? 1 : 0);

    c = cell(grid, "About", cell_w);
    about(c);
}

const ui_card_def_t UI_CARD_DEF_SETTINGS = { .name = "settings", .build = build };
