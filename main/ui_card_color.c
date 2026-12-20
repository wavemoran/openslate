// Custom color card (SPEC section 7, card 16): a child of the player card.
// Pick a background and a text color from the 9 x 3 swatch grid and watch the
// preview chip; Use writes both to the player card's working copy.
//
// Portrait: 320 px cannot hold nine 44 px columns (nine swatches would be 28 px
// wide), so the grid is turned: one row per hue (neutrals first) with its deep,
// mid and light tints as 3 columns, 9 rows of 32 px tall by about 94 wide.
#include <stdio.h>
#include <string.h>

#include "counter.h"
#include "images/aspect_icons.h"
#include "slate_color.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

static struct {
    slate_player_t *target;
    uint8_t seat;
    uint32_t bg, text;         // the colors being edited
    bool editing_text;
    lv_obj_t *chip, *chip_icon, *chip_label;
    lv_obj_t *toggle[2], *dot[2];
    lv_obj_t *swatch[SLATE_COLOR_SWATCH_COUNT];
} s;

static lv_color_t shown(uint32_t rgb)
{
    return lv_color_hex(slate_color_snap565(rgb));
}

static void refresh(void)
{
    lv_obj_set_style_bg_color(s.chip, shown(s.bg), 0);
    lv_obj_set_style_text_color(s.chip_label, shown(s.text), 0);

    const uint32_t colors[2] = { s.bg, s.text };
    for (int i = 0; i < 2; i++) {
        const bool on = (i == 1) == s.editing_text;
        ui_button_set_style(s.toggle[i], on ? UI_BTN_PRIMARY : UI_BTN_SECONDARY);
        lv_obj_set_style_bg_color(s.dot[i], shown(colors[i]), 0);
        lv_obj_set_style_border_color(s.dot[i], on ? UI_COLOR_VIOLET_INK : UI_COLOR_LINE_STRONG, 0);
    }
    const uint32_t current = s.editing_text ? s.text : s.bg;
    for (int i = 0; i < SLATE_COLOR_SWATCH_COUNT; i++) {
        lv_obj_set_style_outline_width(s.swatch[i], SLATE_COLOR_SWATCHES[i] == current ? 2 : 0, 0);
    }
}

static void toggle_cb(lv_event_t *e)
{
    s.editing_text = (bool)(intptr_t)lv_event_get_user_data(e);
    refresh();
}

static void swatch_cb(lv_event_t *e)
{
    const uint32_t rgb = SLATE_COLOR_SWATCHES[(intptr_t)lv_event_get_user_data(e)];
    if (s.editing_text) {
        s.text = rgb;
    } else {
        s.bg = rgb;
    }
    refresh();
}

static void use_cb(lv_event_t *e)
{
    (void)e;
    s.target->bg = s.bg;
    s.target->text = s.text;
    ui_card_player_refresh();
    ui_card_pop();
}

// ---- Layout ----

static void make_chip(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *chip = ui_flex(parent, true, 6);
    lv_obj_set_size(chip, w, h);
    lv_obj_set_style_radius(chip, 3, 0);
    lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
    lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    s.chip = chip;
    s.chip_icon = ui_aspect_icon(chip, s.target->icons[0], ASPECT_SIZE_14x16);
    char name[SLATE_DISPLAY_NAME_MAX];
    char number[UI_NAME_SUFFIX_MAX];
    slate_player_display_name(s.target, s.seat, name, sizeof(name));
    snprintf(number, sizeof(number), " %u", (unsigned)counter_game()->damage[s.seat]);
    // The icon, the gaps and the chip's padding leave the rest: the name is cut
    // (17 px, 13 px, then an ellipsis), the number stays whole.
    ui_name_text_t fitted;
    ui_name_fit(&fitted, name, number, w - 14 - 6 - 12, false);
    s.chip_label = ui_label(chip, fitted.text, fitted.font, UI_COLOR_BONE);
}

static void make_toggle(lv_obj_t *row, int index, const char *text)
{
    lv_obj_t *btn = ui_button(row, text, &slate_font_17, UI_BTN_SECONDARY, toggle_cb, (void *)(intptr_t)index);
    lv_obj_set_size(btn, 0, 44);
    lv_obj_set_flex_grow(btn, 1);
    lv_obj_set_style_pad_column(btn, 8, 0);
    lv_obj_t *dot = ui_plain(btn);
    lv_obj_set_size(dot, 14, 14);
    lv_obj_set_style_radius(dot, 7, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dot, 1, 0);
    lv_obj_move_to_index(dot, 0);   // before the label
    s.toggle[index] = btn;
    s.dot[index] = dot;
}

static void make_swatch(lv_obj_t *grid, int i, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *sw = ui_plain(grid);
    lv_obj_set_pos(sw, x, y);
    lv_obj_set_size(sw, w, h);
    lv_obj_set_clickable(sw, true);
    lv_obj_set_style_radius(sw, 3, 0);
    lv_obj_set_style_bg_color(sw, shown(SLATE_COLOR_SWATCHES[i]), 0);
    lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, 0);
    if (SLATE_COLOR_SWATCHES[i] == SLATE_COLOR_BLACK) {
        lv_obj_set_style_border_width(sw, 1, 0);
        lv_obj_set_style_border_color(sw, UI_COLOR_LINE_STRONG, 0);
    }
    lv_obj_set_style_outline_color(sw, UI_COLOR_VIOLET, 0);   // a ring with a 2 px gap
    lv_obj_set_style_outline_pad(sw, 2, 0);
    lv_obj_set_style_outline_width(sw, 0, 0);
    lv_obj_add_event_cb(sw, swatch_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    s.swatch[i] = sw;
}

static void build(ui_card_ctx_t *card)
{
    memset(&s, 0, sizeof(s));
    s.target = card->arg;
    s.seat = card->opener;
    s.bg = s.target->bg;
    s.text = s.target->text;

    const int32_t gap = card->portrait ? 6 : 10;
    lv_obj_t *col = ui_card_column(card, gap);
    lv_obj_t *header = ui_card_header(card, col, "Custom color");
    // Back takes the free width; the chip (landscape) and Use sit to its right.
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(header, 10, 0);
    lv_obj_set_flex_grow(lv_obj_get_child(header, 0), 1);
    if (!card->portrait) {
        make_chip(header, 112, 44);
    }
    lv_obj_t *use = ui_button(header, "Use", &slate_font_17, UI_BTN_PRIMARY, use_cb, NULL);
    lv_obj_set_style_pad_hor(use, 18, 0);
    if (card->portrait) {
        make_chip(col, card->w - 28, 36);
    }

    lv_obj_t *toggles = ui_flex(col, true, 6);
    lv_obj_set_size(toggles, LV_PCT(100), 44);
    make_toggle(toggles, 0, "Background");
    make_toggle(toggles, 1, "Text");

    lv_obj_t *grid = ui_plain(col);
    ui_allow_overflow(grid, 5);   // the ring draws outside the swatch
    const int32_t inner = card->w - (card->portrait ? 28 : 32);
    if (!card->portrait) {
        // 9 columns, 5 px gaps, 46 px rows; the width does not divide evenly, so
        // the edges are rounded from the exact positions.
        lv_obj_set_size(grid, inner, 3 * 46 + 2 * 5);
        const float pitch = (inner - 8 * 5) / 9.0f + 5;
        for (int i = 0; i < SLATE_COLOR_SWATCH_COUNT; i++) {
            const int r = i / SLATE_COLOR_SWATCH_COLS, c = i % SLATE_COLOR_SWATCH_COLS;
            const int32_t x0 = (int32_t)(c * pitch + 0.5f);
            const int32_t x1 = (int32_t)(c * pitch + pitch - 5 + 0.5f);
            make_swatch(grid, i, x0, r * 51, x1 - x0, 46);
        }
    } else {
        // Turned: a row per hue (the neutrals first), a column per tint.
        lv_obj_set_size(grid, inner, SLATE_COLOR_SWATCH_COLS * 32 + (SLATE_COLOR_SWATCH_COLS - 1) * 3);
        const int32_t w = (inner - 2 * 6) / 3;
        for (int i = 0; i < SLATE_COLOR_SWATCH_COUNT; i++) {
            const int tint = i / SLATE_COLOR_SWATCH_COLS, hue = i % SLATE_COLOR_SWATCH_COLS;
            make_swatch(grid, i, tint * (w + 6), hue * 35, w, 32);
        }
    }
    refresh();
}

const ui_card_def_t UI_CARD_DEF_CUSTOM_COLOR = { .name = "custom color", .build = build };
