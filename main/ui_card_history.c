// History card (SPEC section 7, card 13): every change of the game, newest
// first, in a list you scroll by touch.
//
// Rows: a fixed pool of row objects (about a screenful plus spares) that is
// recycled as the list scrolls, instead of 200 x 6 objects up front. The list
// is an ordinary LVGL scroll container holding one tall, empty "content" box
// (count x row pitch) that gives it its scroll range, scrollbar and momentum;
// the pool rows are children of that box, moved to the index they show.
#include <stdio.h>
#include <string.h>

#include "counter.h"
#include "images/aspect_icons.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define ROW_PITCH  41   // a 40 px row and its 1 px LINE border
#define POOL_MAX   16   // enough for a portrait screen (420 px = 11 rows) and spares
#define BAR_W      3    // the scroll track and thumb
#define NAME_X     24   // the name starts right of the 16 px icon
#define BAR_GAP    12   // the strip right of the rows that the bar sits in

typedef struct {
    lv_obj_t *root, *icon, *name, *delta, *arrow, *total, *time;
    int32_t index;   // history index (0 = newest) shown, -1 for none
} row_t;

static struct {
    lv_obj_t *list;
    lv_obj_t *content;
    row_t row[POOL_MAX];
    int pool;
    int count;
    int32_t row_w;
    // x of the columns in a row (from its left edge)
    int32_t x_delta, x_total, total_gap;
} s;

// ---- A row ----

// The "to" arrow between the change and the new total (the font has no arrow
// glyph): a short line with a chevron, in MUTED.
static void arrow_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const int32_t y = a.y1 + 5;

    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = UI_COLOR_MUTED;
    line.opa = LV_OPA_COVER;
    line.width = 2;
    line.round_start = 0;
    line.round_end = 0;
    line.p1.x = a.x1;
    line.p1.y = y;
    line.p2.x = a.x1 + 11;
    line.p2.y = y;
    lv_draw_line(layer, &line);
    line.width = 1;
    line.p1.x = a.x1 + 12;   // the head's tip
    line.p1.y = y;
    line.p2.x = a.x1 + 8;
    line.p2.y = y - 3;
    lv_draw_line(layer, &line);
    line.p2.y = y + 3;
    lv_draw_line(layer, &line);
}

static void row_create(row_t *row, bool portrait)
{
    row->index = -1;
    lv_obj_t *root = ui_plain(s.content);
    lv_obj_set_size(root, s.row_w, ROW_PITCH);
    lv_obj_set_style_border_width(root, 1, 0);
    lv_obj_set_style_border_side(root, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(root, UI_COLOR_LINE, 0);
    row->root = root;

    row->icon = ui_aspect_icon(root, SLATE_ICON_NONE, ASPECT_SIZE_16x18);
    lv_obj_align(row->icon, LV_ALIGN_LEFT_MID, 0, 0);
    row->name = ui_label(root, "", &slate_font_17, UI_COLOR_BONE);
    lv_obj_align(row->name, LV_ALIGN_LEFT_MID, NAME_X, -1);
    row->delta = ui_label(root, "", &slate_font_17, UI_COLOR_BONE);
    lv_obj_align(row->delta, LV_ALIGN_LEFT_MID, s.x_delta, -1);

    row->arrow = ui_plain(root);
    lv_obj_set_size(row->arrow, 13, 10);
    lv_obj_align(row->arrow, LV_ALIGN_LEFT_MID, s.x_total + 2, 1);
    lv_obj_add_event_cb(row->arrow, arrow_draw, LV_EVENT_DRAW_MAIN, NULL);
    row->total = ui_label(root, "", &slate_font_17, UI_COLOR_MUTED);
    lv_obj_align(row->total, LV_ALIGN_LEFT_MID, s.x_total + s.total_gap, -1);

    row->time = ui_label(root, "", &slate_font_13, UI_COLOR_MUTED);
    lv_obj_align(row->time, LV_ALIGN_RIGHT_MID, 0, -1);
    (void)portrait;
}

static void row_show(row_t *row, int32_t index)
{
    const slate_history_entry_t *entry = slate_history_get(counter_history(), (uint16_t)index);
    if (!entry) {
        lv_obj_set_hidden(row->root, true);
        row->index = -1;
        return;
    }
    row->index = index;
    lv_obj_set_hidden(row->root, false);
    lv_obj_set_y(row->root, index * ROW_PITCH);

    char text[SLATE_DISPLAY_NAME_MAX + 8];
    const slate_player_t *player = counter_player(entry->player);
    ui_aspect_icon_set(row->icon, player->icons[0], ASPECT_SIZE_16x18);
    char name[SLATE_DISPLAY_NAME_MAX];
    slate_player_display_name(player, entry->player, name, sizeof(name));
    // The name stops 8 px short of the change column: 17 px, 13 px, then cut.
    ui_name_text_t fitted;
    ui_name_fit(&fitted, name, "", s.x_delta - NAME_X - SLATE_NAME_CLEAR_PX, false);
    lv_obj_set_style_text_font(row->name, fitted.font, 0);
    lv_label_set_text(row->name, fitted.text);
    if (entry->delta < 0) {
        snprintf(text, sizeof(text), UI_MINUS "%d", -entry->delta);
    } else {
        snprintf(text, sizeof(text), "+%d", entry->delta);
    }
    lv_label_set_text(row->delta, text);
    lv_label_set_text_fmt(row->total, "%d", entry->total);
    lv_label_set_text_fmt(row->time, "%02u:%02u", (unsigned)(entry->time_s / 60), (unsigned)(entry->time_s % 60));
}

// Point the pool at the rows around the scroll position.
static void sync(void)
{
    const int32_t top = lv_obj_get_scroll_y(s.list) / ROW_PITCH;
    int32_t first = top - 1;
    if (first > s.count - s.pool) {
        first = s.count - s.pool;
    }
    if (first < 0) {
        first = 0;
    }
    for (int32_t k = first; k < first + s.pool && k < s.count; k++) {
        row_t *row = &s.row[k % s.pool];
        if (row->index != k) {
            row_show(row, k);
        }
    }
}

static void scroll_cb(lv_event_t *e)
{
    (void)e;
    sync();
}

// ---- Card ----

static void build(ui_card_ctx_t *card)
{
    memset(&s, 0, sizeof(s));
    s.count = slate_history_count(counter_history());

    lv_obj_t *col = ui_card_column(card, 4);
    lv_obj_set_style_pad_bottom(col, 0, 0);   // the list runs to the bottom edge
    lv_obj_t *header = ui_card_header(card, col, "History");
    if (s.count > 0) {
        char text[40];
        snprintf(text, sizeof(text), "%d %s \xC2\xB7 newest first", s.count, s.count == 1 ? "change" : "changes");
        ui_label(header, text, &slate_font_13, UI_COLOR_MUTED);
    } else {
        lv_obj_t *empty = ui_flex(col, false, 0);
        lv_obj_set_size(empty, LV_PCT(100), 0);
        lv_obj_set_flex_grow(empty, 1);
        lv_obj_set_flex_align(empty, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        ui_label(empty, "No changes yet", &slate_font_17, UI_COLOR_MUTED);
        return;
    }

    // The view: a track under the scroll container, at the right edge.
    lv_obj_t *view = ui_plain(col);
    lv_obj_set_width(view, LV_PCT(100));
    lv_obj_set_flex_grow(view, 1);
    lv_obj_t *track = ui_plain(view);
    lv_obj_set_size(track, BAR_W, LV_PCT(100));
    lv_obj_align(track, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_bg_color(track, UI_COLOR_LINE, 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);

    s.list = ui_plain(view);
    lv_obj_set_size(s.list, LV_PCT(100), LV_PCT(100));
    lv_obj_set_clickable(s.list, true);   // takes the touch that scrolls it
    lv_obj_set_scrollable(s.list, true);
    lv_obj_set_scroll_dir(s.list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s.list, LV_SCROLLBAR_MODE_ON);
    lv_obj_set_style_width(s.list, BAR_W, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(s.list, UI_COLOR_VIOLET_LINE, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(s.list, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(s.list, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_all(s.list, 0, LV_PART_SCROLLBAR);
    lv_obj_add_event_cb(s.list, scroll_cb, LV_EVENT_SCROLL, NULL);

    s.row_w = card->w - (card->portrait ? 28 : 32) - BAR_GAP;
    // Columns from the right: time, new total, change (landscape 64 / 64 / 64).
    const int32_t col_time = card->portrait ? 52 : 64;
    const int32_t col_total = card->portrait ? 56 : 64;
    const int32_t col_delta = card->portrait ? 44 : 64;
    s.x_total = s.row_w - col_time - col_total;
    s.x_delta = s.x_total - col_delta;
    s.total_gap = card->portrait ? 18 : 22;

    s.content = ui_plain(s.list);
    lv_obj_set_pos(s.content, 0, 0);
    lv_obj_set_size(s.content, s.row_w, s.count * ROW_PITCH);

    lv_obj_update_layout(col);
    const int32_t view_h = lv_obj_get_height(view);
    s.pool = (view_h + ROW_PITCH - 1) / ROW_PITCH + 3;   // visible rows (partial too) + a spare either side
    if (s.pool > POOL_MAX) {
        s.pool = POOL_MAX;
    }
    if (s.pool > s.count) {
        s.pool = s.count;
    }
    for (int i = 0; i < s.pool; i++) {
        row_create(&s.row[i], card->portrait);
    }
    sync();
    if (s.count * ROW_PITCH <= view_h) {   // nothing to scroll: no bar
        lv_obj_set_scrollbar_mode(s.list, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_hidden(track, true);
    }
}

const ui_card_def_t UI_CARD_DEF_HISTORY = { .name = "history", .build = build };
