// Reset card (SPEC section 7, card 08): confirm starting this game over.
#include <math.h>
#include <stdio.h>

#include "counter.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define ICON_SIZE 16

// The "back to start" glyph (the PNG's counter-clockwise arrow): an open ring
// with an arrowhead at its top end. The 17 px font has no arrow glyph.
static void icon_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const int32_t cx = a.x1 + ICON_SIZE / 2, cy = a.y1 + ICON_SIZE / 2 + 1;

    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.color = UI_COLOR_VIOLET;
    arc.opa = LV_OPA_COVER;
    arc.width = 2;
    arc.radius = 6;
    arc.center.x = cx;
    arc.center.y = cy;
    arc.start_angle = 300;   // clockwise from 3 o'clock: up and a bit right ...
    arc.end_angle = 240;     // ... round the bottom to up and a bit left
    lv_draw_arc(layer, &arc);

    // Arrowhead at the start (the top), pointing left.
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = UI_COLOR_VIOLET;
    line.opa = LV_OPA_COVER;
    line.width = 2;
    const int32_t tx = cx + 3, ty = cy - 5;   // the arc's start point
    line.p1.x = tx; line.p1.y = ty;
    line.p2.x = tx + 4; line.p2.y = ty - 3;
    lv_draw_line(layer, &line);
    line.p2.x = tx + 4; line.p2.y = ty + 3;
    lv_draw_line(layer, &line);
}

static void list_item(lv_obj_t *list, bool resets, const char *text)
{
    lv_obj_t *row = ui_flex(list, true, 10);
    lv_obj_set_width(row, LV_PCT(100));
    if (resets) {
        lv_obj_t *icon = ui_plain(row);
        lv_obj_set_size(icon, ICON_SIZE, ICON_SIZE + 6);
        lv_obj_add_event_cb(icon, icon_draw, LV_EVENT_DRAW_MAIN, NULL);
    } else {
        ui_label(row, "=", &slate_font_17, UI_COLOR_MUTED);
    }
    lv_obj_t *label = ui_label(row, text, &slate_font_17, resets ? UI_COLOR_BONE : UI_COLOR_MUTED);
    lv_obj_set_flex_grow(label, 1);
}

static void cancel_cb(lv_event_t *e)
{
    (void)e;
    ui_card_pop();
}

static void reset_cb(lv_event_t *e)
{
    (void)e;
    counter_reset_game(lv_tick_get());
    ui_card_close_all();   // back to the board, rebuilt with the zeros
}

static void build(ui_card_ctx_t *card)
{
    lv_obj_t *col = ui_card_column(card, 12);
    ui_card_header(card, col, "Reset");
    ui_label(col, "Start this game over?", &slate_font_28, UI_COLOR_BONE);

    lv_obj_t *list = ui_flex(col, false, 8);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_flex_grow(list, 1);
    char text[64];
    const unsigned players = counter_game()->player_count;
    if (players == 1) {
        snprintf(text, sizeof(text), "Damage back to 0");
    } else {
        snprintf(text, sizeof(text), "Damage back to 0 for all %u players", players);
    }
    list_item(list, true, text);
    list_item(list, true, "History cleared");
    const char *timer_note = slate_timer_reset_note(counter_settings()->timer_enabled, slate_timer_running(counter_timer()));
    if (timer_note) {
        list_item(list, false, timer_note);   // the timer is kept: in the "stays" group
    }
    list_item(list, false, "Players, names, icons and colors stay");

    lv_obj_t *row = ui_flex(col, true, 8);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_t *cancel = ui_button(row, "Cancel", &slate_font_17, UI_BTN_SECONDARY, cancel_cb, NULL);
    lv_obj_set_size(cancel, 0, 52);
    lv_obj_set_flex_grow(cancel, 1);
    lv_obj_t *go = ui_button(row, "Reset game", &slate_font_17, UI_BTN_PRIMARY, reset_cb, NULL);
    lv_obj_set_size(go, 0, 52);
    lv_obj_set_flex_grow(go, 2);
}

const ui_card_def_t UI_CARD_DEF_RESET = { .name = "reset", .build = build };
