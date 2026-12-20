// Game setup card (SPEC section 7, cards 09 and 10): player count, counting
// mode and Start. Start begins a new game and saves the choices as that player
// count's default (counting mode in its preset, the count as the last used).
// With 2 players selected a "2P facing" row shows (Opposite / Same way): it is
// not part of Start, it is saved at once like the Settings card's choices, and the
// board uses it when the card closes (Back or Start), so it can change mid-match.
#include <stdio.h>

#include "counter.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define DIAGRAM_W 54
#define DIAGRAM_H 36

static ui_card_ctx_t *s_card;
static uint8_t s_count;          // chosen player count, 1..4
static uint8_t s_mode;           // chosen slate_count_mode_t
static lv_obj_t *s_tile[4];
static lv_obj_t *s_number[4];
static lv_obj_t *s_start;
static lv_obj_t *s_note;
static ui_segment_t s_segment;
static ui_segment_t s_facing;
static lv_obj_t *s_facing_box;   // the 2P facing row (landscape) or label + segment (portrait); 2 players only

// ---- Seating diagrams (SVG in the design: 54 x 36, 2 px strokes) ----

static void line(lv_layer_t *layer, lv_color_t color, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = color;
    dsc.opa = LV_OPA_COVER;
    dsc.width = 2;
    dsc.round_start = dsc.round_end = 0;
    dsc.p1.x = x1; dsc.p1.y = y1;
    dsc.p2.x = x2; dsc.p2.y = y2;
    lv_draw_line(layer, &dsc);
}

static void outline(lv_layer_t *layer, lv_color_t color, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_TRANSP;
    dsc.border_color = color;
    dsc.border_opa = LV_OPA_COVER;
    dsc.border_width = 2;
    dsc.radius = 5;
    const lv_area_t area = { x1, y1, x2, y2 };
    lv_draw_rect(layer, &dsc, &area);
}

static void diagram_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const int count = (int)(intptr_t)lv_event_get_user_data(e);
    const bool selected = count == s_count;
    const lv_color_t edge = selected ? UI_COLOR_BONE : UI_COLOR_MUTED;
    const int32_t x = a.x1, y = a.y1;

    if (count == 2) {
        outline(layer, edge, x + 14, y, x + 39, y + DIAGRAM_H - 1);
        line(layer, UI_COLOR_AMBER, x + 15, y + 17, x + 38, y + 17);
        return;
    }
    outline(layer, edge, x, y, x + DIAGRAM_W - 1, y + DIAGRAM_H - 1);
    if (count == 3) {
        // TODO(design): 3P tile diagram. The PNG still shows the old T. This is
        // the 4P board with the far-right seat (top right) drawn empty: that
        // quadrant has no outline (owner decision 2026-11-30, SPEC section 3).
        lv_draw_rect_dsc_t clear;
        lv_draw_rect_dsc_init(&clear);
        clear.bg_color = lv_obj_get_style_bg_color(lv_obj_get_parent(obj), 0);
        clear.bg_opa = LV_OPA_COVER;
        const lv_area_t hole = { x + 27, y, x + DIAGRAM_W - 1, y + 15 };
        lv_draw_rect(layer, &clear, &hole);
    }
    if (count >= 3) {
        line(layer, UI_COLOR_AMBER, x + 26, y + 1, x + 26, y + DIAGRAM_H - 2);
        line(layer, UI_COLOR_AMBER, x + 1, y + 17, x + DIAGRAM_W - 2, y + 17);
    }
}

// ---- State to widgets ----

static void refresh(void)
{
    for (int i = 0; i < 4; i++) {
        const bool on = i + 1 == s_count;
        ui_tile_set_selected(s_tile[i], on);
        lv_obj_set_style_text_color(s_number[i], on ? UI_COLOR_VIOLET : UI_COLOR_BONE, 0);
        lv_obj_invalidate(s_tile[i]);
    }
    char text[160];
    snprintf(text, sizeof(text), "Start \xC2\xB7 %u player%s", s_count, s_count == 1 ? "" : "s");
    ui_button_set_text(s_start, text);
    // The short note in portrait, and in landscape with the 2P facing row shown (it needs the room).
    if (s_card->portrait || s_count == 2) {
        snprintf(text, sizeof(text), "Damage starts at 0 and counts up to 99.");
    } else {
        snprintf(text, sizeof(text),
                 "Damage starts at 0 and counts up to 99. Saved as the %u-player default; "
                 "names, icons and colors carry over.", s_count);
    }
    lv_label_set_text(s_note, text);
    ui_segment_select(&s_segment, s_mode);
    // Hidden (and out of the flex flow) unless 2 players are selected here.
    lv_obj_set_hidden(s_facing_box, s_count != 2);
    ui_segment_select(&s_facing, counter_settings()->facing_2p == SLATE_FACING_SAME ? 1 : 0);
}

static void tile_cb(lv_event_t *e)
{
    s_count = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    // Each count keeps its own counting mode: show the one saved for it.
    slate_settings_t settings = *counter_settings();
    s_mode = slate_settings_preset(&settings, s_count)->counting_mode;
    refresh();
}

static void mode_cb(ui_segment_t *segment, int index)
{
    (void)segment;
    s_mode = (uint8_t)index;
    refresh();
}

// 2P facing: saved now, shown by the board when the card closes. No new game, no score, timer or history change.
static void facing_cb(ui_segment_t *segment, int index)
{
    (void)segment;
    slate_settings_t settings = *counter_settings();
    settings.facing_2p = (uint8_t)index;   // slate_facing_t order
    counter_set_settings(&settings, lv_tick_get());
    refresh();
}

static void start_cb(lv_event_t *e)
{
    (void)e;
    const uint32_t now = lv_tick_get();
    counter_new_game(s_count, now);
    slate_settings_t settings = *counter_settings();
    slate_settings_preset(&settings, s_count)->counting_mode = s_mode;
    counter_set_settings(&settings, now);
    ui_card_close_all();   // the board, rebuilt for the new count
}

// ---- Layout ----

static lv_obj_t *make_start(lv_obj_t *parent, int32_t height, int32_t pad_x)
{
    lv_obj_t *btn = ui_button(parent, "Start", &slate_font_17, UI_BTN_PRIMARY, start_cb, NULL);
    lv_obj_set_height(btn, height);
    lv_obj_set_style_pad_hor(btn, pad_x, 0);
    return btn;
}

static void make_tile(lv_obj_t *parent, int index, int32_t w, int32_t h)
{
    lv_obj_t *tile = ui_tile(parent, tile_cb, (void *)(intptr_t)(index + 1));
    lv_obj_set_size(tile, w, h);
    lv_obj_t *diagram = ui_plain(tile);
    lv_obj_set_size(diagram, DIAGRAM_W, DIAGRAM_H);
    lv_obj_add_event_cb(diagram, diagram_draw, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)(index + 1));
    char digit[2] = { (char)('1' + index), 0 };
    s_number[index] = ui_label(tile, digit, &slate_font_17, UI_COLOR_BONE);
    s_tile[index] = tile;
}

static lv_obj_t *spacer(lv_obj_t *parent)
{
    lv_obj_t *s = ui_plain(parent);
    lv_obj_set_size(s, 1, 0);
    lv_obj_set_flex_grow(s, 1);
    return s;
}

static void build(ui_card_ctx_t *card)
{
    s_card = card;
    s_count = counter_game()->player_count;
    s_mode = (uint8_t)counter_counting_mode();
    static const char *const modes[2] = { UI_MINUS " left \xC2\xB7 right +", UI_MINUS " bottom \xC2\xB7 top +" };
    static const char *const facing[2] = { "Opposite", "Same way" };

    lv_obj_t *col = ui_card_column(card, 12);
    lv_obj_t *header = ui_card_header(card, col, "Game setup");
    if (!card->portrait) {
        s_start = make_start(header, 44, 22);
        lv_obj_t *tiles = ui_flex(col, true, 8);
        lv_obj_set_width(tiles, LV_PCT(100));
        for (int i = 0; i < 4; i++) {
            make_tile(tiles, i, 0, 96);
            lv_obj_set_flex_grow(s_tile[i], 1);
        }
        lv_obj_t *row = ui_flex(col, true, 8);
        lv_obj_set_size(row, LV_PCT(100), 44);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *label = ui_label(row, "Tap to count", &slate_font_13, UI_COLOR_MUTED);
        lv_obj_set_width(label, 96);
        ui_segment_create(&s_segment, row, modes, 2, &slate_font_13, 44, 8, mode_cb, NULL);
        lv_obj_set_flex_grow(s_segment.root, 1);
        lv_obj_set_width(s_segment.root, 0);
        s_facing_box = ui_flex(col, true, 8);
        lv_obj_set_size(s_facing_box, LV_PCT(100), 44);
        lv_obj_set_flex_align(s_facing_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_width(ui_label(s_facing_box, "2P facing", &slate_font_13, UI_COLOR_MUTED), 96);
        ui_segment_create(&s_facing, s_facing_box, facing, 2, &slate_font_13, 44, 8, facing_cb, NULL);
        lv_obj_set_flex_grow(s_facing.root, 1);
        lv_obj_set_width(s_facing.root, 0);
        spacer(col);
        s_note = ui_label(col, "", &slate_font_13, UI_COLOR_MUTED);
        lv_obj_set_width(s_note, LV_PCT(100));
    } else {
        lv_obj_set_height(ui_label(col, "Players", &slate_font_13, UI_COLOR_MUTED), 15);
        lv_obj_t *tiles = ui_flex(col, true, 8);
        lv_obj_set_width(tiles, LV_PCT(100));
        lv_obj_set_flex_flow(tiles, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_row(tiles, 8, 0);
        for (int i = 0; i < 4; i++) {
            make_tile(tiles, i, 142, 84);
        }
        lv_obj_set_height(ui_label(col, "Tap to count", &slate_font_13, UI_COLOR_MUTED), 15);
        ui_segment_create(&s_segment, col, modes, 2, &slate_font_13, 44, 8, mode_cb, NULL);
        s_facing_box = ui_flex(col, false, 6);
        lv_obj_set_width(s_facing_box, LV_PCT(100));
        lv_obj_set_height(ui_label(s_facing_box, "2P facing", &slate_font_13, UI_COLOR_MUTED), 15);
        ui_segment_create(&s_facing, s_facing_box, facing, 2, &slate_font_13, 44, 8, facing_cb, NULL);
        s_note = ui_label(col, "", &slate_font_13, UI_COLOR_MUTED);
        lv_obj_set_width(s_note, LV_PCT(100));
        spacer(col);
        s_start = make_start(col, 52, 0);
        lv_obj_set_width(s_start, LV_PCT(100));
    }
    refresh();
}

const ui_card_def_t UI_CARD_DEF_GAME_SETUP = { .name = "game setup", .build = build };
