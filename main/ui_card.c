#include "ui_card.h"

#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "images/aspect_icons.h"
#include "orientation.h"
#include "ui.h"
#include "ui_internal.h"

static const char *TAG = "ui_card";

#define MAX_CARDS 4

static ui_card_ctx_t s_stack[MAX_CARDS];
static int s_depth;

// ---- Stack ----

// The display rotation for a card opened by `opener` on the current board.
static lv_display_rotation_t facing(const slate_layout_t *layout, uint8_t opener, bool *far)
{
    *far = layout->panel[opener].rotation == 180;
    if (layout->width < layout->height) {   // the 2P board
        return *far ? LV_DISPLAY_ROTATION_180 : LV_DISPLAY_ROTATION_0;
    }
    return *far ? BOARD_LANDSCAPE_ROTATION_FAR : BOARD_LANDSCAPE_ROTATION;
}

static ui_card_ctx_t *show(const ui_card_def_t *def, uint8_t opener, void *arg, lv_display_rotation_t rotation,
                           bool far, bool portrait)
{
    if (s_depth >= MAX_CARDS) {
        return NULL;
    }
    ui_rotate(rotation);   // first: the new screen takes the new size
    ui_card_ctx_t *card = &s_stack[s_depth];
    memset(card, 0, sizeof(*card));
    card->def = def;
    card->opener = opener;
    card->arg = arg;
    card->rotation = rotation;
    card->far = far;
    card->portrait = portrait;
    card->w = portrait ? 320 : 480;
    card->h = portrait ? 480 : 320;

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    card->screen = screen;
    s_depth++;
    def->build(card);
    lv_screen_load(screen);
    ESP_LOGI(TAG, "open %s (depth %d)", def->name, s_depth);
    return card;
}

ui_card_ctx_t *ui_card_push(const ui_card_def_t *def, uint8_t opener, void *arg)
{
    const slate_layout_t *layout = ui_board_layout();
    if (s_depth > 0) {   // already open: stack on the top card
        return ui_card_push_child(def, arg);
    }
    if (opener >= layout->player_count) {
        opener = 0;
    }
    bool far;
    const lv_display_rotation_t rotation = facing(layout, opener, &far);
    return show(def, opener, arg, rotation, far, layout->width < layout->height);
}

ui_card_ctx_t *ui_card_push_child(const ui_card_def_t *def, void *arg)
{
    if (s_depth == 0) {
        return NULL;
    }
    const ui_card_ctx_t *top = &s_stack[s_depth - 1];
    return show(def, top->opener, arg, top->rotation, top->far, top->portrait);
}

static void delete_top(void)
{
    ui_card_ctx_t *card = &s_stack[--s_depth];
    if (card->def->destroy) {
        card->def->destroy(card);
    }
    lv_obj_delete(card->screen);
    card->screen = NULL;
}

bool ui_card_pop(void)
{
    if (s_depth == 0) {
        return false;
    }
    if (s_depth == 1) {
        const bool from_ring = s_stack[0].from_ring;
        const uint8_t opener = s_stack[0].opener;
        ui_rebuild();   // the board's rotation and a fresh board; discards the card
        if (from_ring) {
            ui_open_ring(opener);   // one step back is the menu
        }
        return true;
    }
    lv_obj_t *parent = s_stack[s_depth - 2].screen;
    lv_screen_load(parent);
    delete_top();
    return true;
}

void ui_card_close_all(void)
{
    ui_rebuild();
}

void ui_card_discard_all(void)
{
    while (s_depth > 0) {
        delete_top();
    }
}

bool ui_card_is_open(void)
{
    return s_depth > 0;
}

ui_card_ctx_t *ui_card_top(void)
{
    return s_depth > 0 ? &s_stack[s_depth - 1] : NULL;
}

void ui_card_tick(uint32_t now_ms)
{
    ui_card_ctx_t *card = ui_card_top();
    if (card && card->def->tick) {
        card->def->tick(card, now_ms);
    }
}

// ---- Basic pieces ----

lv_obj_t *ui_flex(lv_obj_t *parent, bool row, int32_t gap)
{
    lv_obj_t *obj = ui_plain(parent);
    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(obj, row ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    if (row) {
        lv_obj_set_style_pad_column(obj, gap, 0);
    } else {
        lv_obj_set_style_pad_row(obj, gap, 0);
    }
    return obj;
}

lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_remove_style_all(label);
    lv_obj_set_clickable(label, false);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_label_set_text(label, text);
    return label;
}

lv_obj_t *ui_card_column(ui_card_ctx_t *card, int32_t gap)
{
    lv_obj_t *col = ui_plain(card->screen);
    lv_obj_set_pos(col, 0, 0);
    lv_obj_set_size(col, card->w, card->h);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_top(col, 12, 0);
    lv_obj_set_style_pad_bottom(col, 14, 0);
    lv_obj_set_style_pad_left(col, card->portrait ? 14 : 16, 0);
    lv_obj_set_style_pad_right(col, card->portrait ? 14 : 16, 0);
    lv_obj_set_style_pad_row(col, gap, 0);
    return col;
}

// ---- Header ----

static void back_cb(lv_event_t *e)
{
    (void)e;
    ui_card_pop();
}

// The chevron's points (a 12 x 18 box), as the design's SVG polyline.
static const lv_point_precise_t CHEVRON[] = { { 10, 2 }, { 3, 9 }, { 10, 16 } };

lv_obj_t *ui_card_header(ui_card_ctx_t *card, lv_obj_t *parent, const char *title)
{
    (void)card;
    lv_obj_t *row = ui_plain(parent);
    lv_obj_set_size(row, LV_PCT(100), 44);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *back = ui_plain(row);
    lv_obj_set_size(back, LV_SIZE_CONTENT, 44);
    lv_obj_set_style_pad_right(back, 8, 0);
    lv_obj_set_style_pad_column(back, 8, 0);
    lv_obj_set_flex_flow(back, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(back, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_clickable(back, true);
    lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *chevron = lv_line_create(back);
    lv_obj_remove_style_all(chevron);
    lv_obj_set_clickable(chevron, false);
    lv_obj_set_size(chevron, 12, 18);
    lv_line_set_points(chevron, CHEVRON, 3);
    lv_obj_set_style_line_width(chevron, 3, 0);
    lv_obj_set_style_line_color(chevron, UI_COLOR_VIOLET, 0);
    ui_label(back, title, &slate_font_17, UI_COLOR_BONE);
    return row;
}

// ---- Buttons ----

static void apply_style(lv_obj_t *btn, ui_btn_style_t style)
{
    const bool primary = style == UI_BTN_PRIMARY;
    lv_obj_set_style_bg_color(btn, primary ? UI_COLOR_VIOLET : UI_COLOR_PANEL, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn, primary ? 0 : 1, 0);
    lv_obj_set_style_border_color(btn, UI_COLOR_LINE_STRONG, 0);
    lv_obj_set_style_text_color(btn, primary ? UI_COLOR_VIOLET_INK : UI_COLOR_BONE, 0);
    // Pressed: a lighter violet, or the pressed band for the neutral button.
    lv_obj_set_style_bg_color(btn, primary ? lv_color_mix(UI_COLOR_BONE, UI_COLOR_VIOLET, 90) : UI_COLOR_VIOLET_PRESSED,
                              LV_STATE_PRESSED);
}

lv_obj_t *ui_button(lv_obj_t *parent, const char *text, const lv_font_t *font, ui_btn_style_t style,
                    lv_event_cb_t cb, void *user)
{
    lv_obj_t *btn = ui_plain(parent);
    lv_obj_set_size(btn, LV_SIZE_CONTENT, 44);
    lv_obj_set_clickable(btn, true);
    lv_obj_set_style_radius(btn, 3, 0);
    lv_obj_set_style_text_font(btn, font, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    apply_style(btn, style);
    lv_obj_set_style_text_color(btn, lv_obj_get_style_text_color(btn, LV_PART_MAIN), 0);
    lv_obj_t *label = lv_label_create(btn);
    lv_obj_remove_style_all(label);
    lv_obj_set_clickable(label, false);
    lv_label_set_text(label, text);
    if (cb) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
    }
    return btn;
}

void ui_button_set_style(lv_obj_t *btn, ui_btn_style_t style)
{
    apply_style(btn, style);
}

void ui_button_set_text(lv_obj_t *btn, const char *text)
{
    lv_label_set_text(lv_obj_get_child(btn, 0), text);
}

void ui_button_set_enabled(lv_obj_t *btn, bool enabled)
{
    lv_obj_set_clickable(btn, enabled);
    lv_obj_set_style_opa(btn, enabled ? LV_OPA_COVER : LV_OPA_40, 0);
}

// ---- Tile ----

lv_obj_t *ui_tile(lv_obj_t *parent, lv_event_cb_t cb, void *user)
{
    lv_obj_t *tile = ui_plain(parent);
    lv_obj_set_size(tile, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_clickable(tile, true);
    lv_obj_set_style_radius(tile, 3, 0);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(tile, 8, 0);
    ui_tile_set_selected(tile, false);
    if (cb) {
        lv_obj_add_event_cb(tile, cb, LV_EVENT_CLICKED, user);
    }
    return tile;
}

void ui_tile_set_selected(lv_obj_t *tile, bool selected)
{
    lv_obj_set_style_bg_color(tile, selected ? UI_COLOR_VIOLET_PRESSED : UI_COLOR_PANEL, 0);
    lv_obj_set_style_border_width(tile, selected ? 2 : 1, 0);
    lv_obj_set_style_border_color(tile, selected ? UI_COLOR_VIOLET : UI_COLOR_LINE_STRONG, 0);
    lv_obj_invalidate(tile);
}

// ---- Stepper ----

static void step_cb(lv_event_t *e)
{
    ui_stepper_t *stepper = lv_event_get_user_data(e);
    const lv_obj_t *target = lv_event_get_current_target(e);
    if (stepper->cb) {
        stepper->cb(stepper, target == stepper->plus ? 1 : -1);
    }
}

void ui_stepper_create(ui_stepper_t *stepper, lv_obj_t *parent, const ui_stepper_cfg_t *cfg)
{
    memset(stepper, 0, sizeof(*stepper));
    stepper->cb = cfg->cb;
    stepper->user = cfg->user;
    lv_obj_t *row = ui_plain(parent);
    lv_obj_set_size(row, LV_PCT(100), cfg->btn_h);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    stepper->root = row;

    stepper->minus = ui_button(row, cfg->minus_text, cfg->btn_font, UI_BTN_SECONDARY, step_cb, stepper);
    lv_obj_set_size(stepper->minus, cfg->btn_w, cfg->btn_h);

    lv_obj_t *slot = ui_plain(row);
    lv_obj_set_height(slot, cfg->btn_h);
    lv_obj_set_flex_grow(slot, 1);
    lv_obj_set_flex_flow(slot, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(slot, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(slot, 4, 0);
    stepper->value = ui_label(slot, "", cfg->value_font, UI_COLOR_BONE);
    if (cfg->unit) {
        stepper->unit = ui_label(slot, cfg->unit, &slate_font_13, UI_COLOR_MUTED);
    }
    // The slot centers its content; the unit sits on the value's baseline.
    lv_obj_set_flex_align(slot, LV_FLEX_ALIGN_CENTER, cfg->unit ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    if (cfg->unit) {
        // Bottom-aligned boxes put the unit's baseline off the value's by the
        // difference of the two fonts' descents.
        lv_obj_set_style_pad_bottom(slot, (cfg->btn_h - cfg->value_font->line_height) / 2, 0);
        lv_obj_set_style_translate_y(stepper->unit, slate_font_13.base_line - cfg->value_font->base_line, 0);
    }

    stepper->plus = ui_button(row, cfg->plus_text, cfg->btn_font, UI_BTN_SECONDARY, step_cb, stepper);
    lv_obj_set_size(stepper->plus, cfg->btn_w, cfg->btn_h);
}

void ui_stepper_set_value(ui_stepper_t *stepper, const char *text)
{
    lv_label_set_text(stepper->value, text);
}

// ---- Segment ----

static void segment_cb(lv_event_t *e)
{
    ui_segment_t *segment = lv_event_get_user_data(e);
    const lv_obj_t *target = lv_event_get_current_target(e);
    for (int i = 0; i < segment->count; i++) {
        if (segment->btn[i] == target) {
            if (segment->cb) {
                segment->cb(segment, i);
            }
            return;
        }
    }
}

void ui_segment_create(ui_segment_t *segment, lv_obj_t *parent, const char *const *labels, int count,
                       const lv_font_t *font, int32_t height, int32_t gap, ui_segment_fn_t cb, void *user)
{
    memset(segment, 0, sizeof(*segment));
    if (count > UI_SEGMENT_MAX) {
        count = UI_SEGMENT_MAX;
    }
    segment->count = count;
    segment->selected = -1;
    segment->cb = cb;
    segment->user = user;
    lv_obj_t *row = ui_plain(parent);
    lv_obj_set_size(row, LV_PCT(100), height);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, gap, 0);
    segment->root = row;
    for (int i = 0; i < count; i++) {
        segment->btn[i] = ui_button(row, labels[i], font, UI_BTN_SECONDARY, segment_cb, segment);
        lv_obj_set_height(segment->btn[i], height);
        lv_obj_set_flex_grow(segment->btn[i], 1);
    }
}

void ui_segment_select(ui_segment_t *segment, int index)
{
    segment->selected = index;
    for (int i = 0; i < segment->count; i++) {
        ui_button_set_style(segment->btn[i], i == index ? UI_BTN_PRIMARY : UI_BTN_SECONDARY);
    }
}

// ---- Aspect icons ----

void ui_aspect_icon_set(lv_obj_t *img, uint8_t icon, uint8_t size_index)
{
    const lv_image_dsc_t *dsc = aspect_icon(icon, size_index);
    if (!dsc) {
        lv_obj_set_hidden(img, true);
        return;
    }
    lv_image_set_src(img, dsc);
    lv_obj_set_size(img, dsc->header.w, dsc->header.h);
    lv_obj_set_hidden(img, false);
}

lv_obj_t *ui_aspect_icon(lv_obj_t *parent, uint8_t icon, uint8_t size_index)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_obj_remove_style_all(img);
    lv_obj_set_clickable(img, false);
    lv_obj_set_scrollable(img, false);
    ui_aspect_icon_set(img, icon, size_index);
    return img;
}

static void ext_size_cb(lv_event_t *e)
{
    lv_event_set_ext_draw_size(e, (int32_t)(intptr_t)lv_event_get_user_data(e));
}

void ui_allow_overflow(lv_obj_t *obj, int32_t px)
{
    lv_obj_set_overflow_visible(obj, true);
    lv_obj_add_event_cb(obj, ext_size_cb, LV_EVENT_REFR_EXT_DRAW_SIZE, (void *)(intptr_t)px);
    lv_obj_refresh_ext_draw_size(obj);
}
