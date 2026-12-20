// Player card (SPEC section 7, card 11): name, up to three aspect icons in pick
// order, and the colors. Everything is edited on a working copy; Done stores it
// for the seat, back throws it away. The name keyboard (15) and the custom
// color card (16) are children that write back into the working copy.
#include <stdio.h>
#include <string.h>

#include "counter.h"
#include "images/aspect_icons.h"
#include "slate_color.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define CIRCLE       40
#define CIRCLE_COUNT (SLATE_COLOR_PRESET_COUNT + 1)   // the presets and the "+"
#define CUSTOM_INDEX SLATE_COLOR_PRESET_COUNT

static struct {
    uint8_t seat;
    slate_player_t work;
    lv_obj_t *name_row, *name_group;
    int32_t row_w;              // the name row's width
    lv_obj_t *icon[SLATE_ICON_PICKS];
    lv_obj_t *name;
    lv_obj_t *tile[SLATE_ICON_COUNT];
    lv_obj_t *badge[SLATE_ICON_COUNT];
    lv_obj_t *badge_text[SLATE_ICON_COUNT];
    lv_obj_t *circle[CIRCLE_COUNT];
    bool built;
} s;

// ---- Refresh ----

void ui_card_player_refresh(void)
{
    if (!s.built) {
        return;
    }
    const slate_player_t *p = &s.work;

    // Name row: the working profile's icons and name in the player's own text
    // color. On a colored background they sit on a chip of that color, so a dark
    // text color stays readable.
    const bool black_bg = (p->bg & 0xFFFFFF) == SLATE_COLOR_BLACK;
    lv_obj_set_style_bg_opa(s.name_group, black_bg ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s.name_group, lv_color_hex(p->bg), 0);
    lv_obj_set_style_pad_hor(s.name_group, black_bg ? 0 : 8, 0);
    for (int i = 0; i < SLATE_ICON_PICKS; i++) {
        ui_aspect_icon_set(s.icon[i], p->icons[i], ASPECT_SIZE_20x22);
    }
    char name[SLATE_DISPLAY_NAME_MAX];
    slate_player_display_name(p, s.seat, name, sizeof(name));
    // The name gets what the row leaves after the icons, the chip padding, the
    // gaps and "Edit name": 17 px, 13 px, then cut with an ellipsis.
    const int32_t icons_w = slate_player_icon_count(p) * (20 + 6);
    const int32_t avail = s.row_w - 28 - icons_w - 6 - (black_bg ? 0 : 16) - ui_text_width(&slate_font_13, "Edit name") - 12;
    ui_name_text_t fitted;
    ui_name_fit(&fitted, name, "", avail, false);
    lv_obj_set_style_text_font(s.name, fitted.font, 0);
    lv_label_set_text(s.name, fitted.text);
    lv_obj_set_style_text_color(s.name, lv_color_hex(p->text), 0);

    for (int i = 0; i < SLATE_ICON_COUNT; i++) {
        const uint8_t rank = slate_player_icon_rank(p, (uint8_t)i);
        ui_tile_set_selected(s.tile[i], rank > 0);
        lv_obj_set_hidden(s.badge[i], rank == 0);
        if (rank) {
            lv_label_set_text_fmt(s.badge_text[i], "%u", rank);
        }
    }

    int selected = slate_color_find_preset(p->bg, p->text);
    if (selected < 0) {
        selected = CUSTOM_INDEX;
    }
    for (int i = 0; i < CIRCLE_COUNT; i++) {
        lv_obj_set_style_outline_width(s.circle[i], i == selected ? 2 : 0, 0);
    }
}

// ---- Events ----

static void edit_name_cb(lv_event_t *e)
{
    (void)e;
    ui_card_push_child(&UI_CARD_DEF_KEYBOARD, &s.work);
}

static void tile_cb(lv_event_t *e)
{
    if (slate_player_icon_toggle(&s.work, (uint8_t)(intptr_t)lv_event_get_user_data(e))) {
        ui_card_player_refresh();
    }
}

static void circle_cb(lv_event_t *e)
{
    const int index = (int)(intptr_t)lv_event_get_user_data(e);
    if (index == CUSTOM_INDEX) {
        ui_card_push_child(&UI_CARD_DEF_CUSTOM_COLOR, &s.work);
        return;
    }
    s.work.bg = SLATE_COLOR_PRESETS[index].background;
    s.work.text = SLATE_COLOR_PRESETS[index].text;
    ui_card_player_refresh();
}

static void done_cb(lv_event_t *e)
{
    (void)e;
    counter_set_player(s.seat, &s.work, lv_tick_get());
    ui_card_close_all();   // done: the board, rebuilt with the new profile
}

// ---- Layout ----

static void build_name_row(lv_obj_t *col)
{
    lv_obj_t *row = ui_plain(col);
    lv_obj_set_size(row, LV_PCT(100), 48);
    lv_obj_set_clickable(row, true);
    lv_obj_set_style_radius(row, 3, 0);
    lv_obj_set_style_bg_color(row, UI_COLOR_PANEL, 0);
    lv_obj_set_style_bg_color(row, UI_COLOR_VIOLET_PRESSED, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, UI_COLOR_LINE_STRONG, 0);
    lv_obj_set_style_pad_hor(row, 14, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(row, edit_name_cb, LV_EVENT_CLICKED, NULL);
    s.name_row = row;

    lv_obj_t *left = ui_flex(row, true, 6);
    lv_obj_set_style_radius(left, 3, 0);
    lv_obj_set_style_pad_ver(left, 4, 0);
    s.name_group = left;
    lv_obj_set_flex_align(left, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    for (int i = 0; i < SLATE_ICON_PICKS; i++) {
        s.icon[i] = ui_aspect_icon(left, SLATE_ICON_NONE, ASPECT_SIZE_20x22);
    }
    s.name = ui_label(left, "", &slate_font_17, UI_COLOR_BONE);
    lv_obj_set_style_margin_left(s.name, 6, 0);
    ui_label(row, "Edit name", &slate_font_13, UI_COLOR_VIOLET);
}

static void build_tile(lv_obj_t *parent, int icon, int32_t w)
{
    lv_obj_t *tile = ui_tile(parent, tile_cb, (void *)(intptr_t)icon);
    lv_obj_set_size(tile, w, 56);
    lv_obj_set_style_pad_all(tile, 0, 0);
    lv_obj_t *img = ui_aspect_icon(tile, (uint8_t)icon, ASPECT_SIZE_32x36);
    (void)img;

    lv_obj_t *badge = ui_plain(tile);
    lv_obj_set_ignore_layout(badge, true);
    lv_obj_set_size(badge, 18, 18);
    lv_obj_set_style_radius(badge, 9, 0);
    lv_obj_set_style_bg_color(badge, UI_COLOR_VIOLET, 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_align(badge, LV_ALIGN_TOP_RIGHT, -4, 3);
    lv_obj_t *text = ui_label(badge, "1", &slate_font_13, UI_COLOR_VIOLET_INK);
    lv_obj_center(text);
    s.tile[icon] = tile;
    s.badge[icon] = badge;
    s.badge_text[icon] = text;
}

static void build_circle(lv_obj_t *parent, int index)
{
    lv_obj_t *c = ui_plain(parent);
    lv_obj_set_size(c, CIRCLE, CIRCLE);
    lv_obj_set_clickable(c, true);
    lv_obj_set_ext_click_area(c, 2);   // a 44 px target
    lv_obj_set_style_radius(c, CIRCLE / 2, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_outline_color(c, UI_COLOR_VIOLET, 0);   // the selection ring ...
    lv_obj_set_style_outline_pad(c, 3, 0);                    // ... with a 3 px gap
    lv_obj_set_style_outline_width(c, 0, 0);
    lv_obj_add_event_cb(c, circle_cb, LV_EVENT_CLICKED, (void *)(intptr_t)index);

    lv_obj_t *label;
    if (index == CUSTOM_INDEX) {
        lv_obj_set_style_bg_color(c, UI_COLOR_PANEL, 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, UI_COLOR_VIOLET_LINE, 0);
        label = ui_label(c, "+", &slate_font_17, UI_COLOR_VIOLET);
    } else {
        const slate_color_preset_t *preset = &SLATE_COLOR_PRESETS[index];
        lv_obj_set_style_bg_color(c, lv_color_hex(preset->background), 0);
        if (preset->background == SLATE_COLOR_BLACK) {
            lv_obj_set_style_border_width(c, 1, 0);
            lv_obj_set_style_border_color(c, UI_COLOR_LINE_STRONG, 0);
        }
        label = ui_label(c, "0", &slate_font_13, lv_color_hex(preset->text));
    }
    lv_obj_center(label);
    s.circle[index] = c;
}

static void build(ui_card_ctx_t *card)
{
    memset(&s, 0, sizeof(s));
    s.seat = (uint8_t)(uintptr_t)card->arg;
    s.work = *counter_player(s.seat);

    char title[16];
    snprintf(title, sizeof(title), "Player %u", s.seat + 1);
    lv_obj_t *col = ui_card_column(card, 12);
    lv_obj_t *header = ui_card_header(card, col, title);
    lv_obj_t *done = ui_button(header, "Done", &slate_font_17, UI_BTN_PRIMARY, done_cb, NULL);
    lv_obj_set_style_pad_hor(done, 22, 0);

    s.row_w = card->w - (card->portrait ? 28 : 32);
    build_name_row(col);

    lv_obj_t *aspects = ui_flex(col, false, 6);
    lv_obj_set_width(aspects, LV_PCT(100));
    lv_obj_set_height(ui_label(aspects, "Aspects \xC2\xB7 pick up to 3, in order", &slate_font_13, UI_COLOR_MUTED), 15);
    const int32_t inner = card->w - (card->portrait ? 28 : 32);
    lv_obj_t *tiles = ui_flex(aspects, true, 8);
    lv_obj_set_width(tiles, LV_PCT(100));
    lv_obj_set_flex_flow(tiles, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(tiles, 8, 0);
    const int per_row = card->portrait ? 3 : SLATE_ICON_COUNT;
    for (int i = 0; i < SLATE_ICON_COUNT; i++) {
        build_tile(tiles, i, (inner - 8 * (per_row - 1)) / per_row);
    }

    // Landscape: one row of 10. Portrait: two rows of 5. Spread evenly over the
    // width, from the exact (fractional) positions.
    lv_obj_t *circles = col;
    if (card->portrait) {
        circles = ui_flex(col, false, 12);
        lv_obj_set_width(circles, LV_PCT(100));
    }
    const int per_circle_row = card->portrait ? CIRCLE_COUNT / 2 : CIRCLE_COUNT;
    lv_obj_t *row = NULL;
    for (int i = 0; i < CIRCLE_COUNT; i++) {
        if (i % per_circle_row == 0) {
            row = ui_plain(circles);
            lv_obj_set_size(row, LV_PCT(100), CIRCLE);
            ui_allow_overflow(row, 6);   // the ring draws outside the circle
        }
        build_circle(row, i);
        const int32_t x = (int32_t)((float)(i % per_circle_row) * (float)(inner - CIRCLE) / (per_circle_row - 1) + 0.5f);
        lv_obj_set_pos(s.circle[i], x, 0);
    }

    lv_obj_t *note = ui_label(col, "4 backgrounds, 4 text colors, + for custom.", &slate_font_13, UI_COLOR_MUTED);
    lv_obj_set_width(note, LV_PCT(100));

    s.built = true;
    ui_card_player_refresh();
}

static void destroy(ui_card_ctx_t *card)
{
    (void)card;
    s.built = false;
}

const ui_card_def_t UI_CARD_DEF_PLAYER = { .name = "player", .build = build, .destroy = destroy };
