// The hub (2-4 players), the 1P timer pill and menu button, the battery
// indicator and the shared hint. The hub, the pill, the menu button and the
// battery are all objects above the board, so they are never counting targets.
#include <stdio.h>
#include <string.h>

#include "battery.h"
#include "counter.h"
#include "logo.h"
#include "slate_color.h"
#include "slate_timer.h"
#include "ui.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define HUB_BORDER      2
#define HUB_RADIUS      8
#define PILL_X          186
#define PILL_Y          272
#define PILL_W          108
#define PILL_H          32
#define MENU_BACK_W     52      // the mark (44 x 33) plus 4 px all round
#define MENU_BACK_H     41
#define MENU_BACK_RADIUS 11     // the mark's corner radius (7) plus the 4 px
#define PILL_EXT        6       // the pill's touch area grows to 44 px tall
#define GLYPH_W         10
#define GLYPH_H         12
#define HINT_PAD        3
#define HINT_FADE_MS    250
#define HOLD_HUB_TEXT   "Hold for menu"

static const slate_layout_t *s_layout;

static lv_obj_t *s_hub;
static lv_obj_t *s_hub_label;
static lv_obj_t *s_hub_mark;
// The battery inside the hub (3P, 4P): a row of the percent and the glyph.
static lv_obj_t *s_hub_bat;
static lv_obj_t *s_hub_bat_label;
static lv_obj_t *s_hub_bat_glyph;
typedef enum { HUB_MARK, HUB_TIME, HUB_TIME_BATTERY, HUB_BATTERY } hub_state_t;
static int s_hub_state;          // hub_state_t, plus 0x10 when the battery shows no percent
static bool s_hub_time_on;      // the timer is on
static bool s_hub_battery_on;   // the battery shows (setting and a known percent)
static bool s_hub_icon_only;    // ... and the setting is Icon (no percent)
static int32_t s_hub_progress;      // pixels of the outline filled so far
static lv_point_t s_hub_press;
static ui_owner_t s_hub_owner;      // the finger that is pressing the hub

static lv_obj_t *s_pill;
static lv_obj_t *s_pill_label;
static lv_obj_t *s_pill_glyph;
static bool s_glyph_running;

static lv_obj_t *s_menu;

static lv_obj_t *s_battery;
static lv_obj_t *s_battery_label;
static lv_obj_t *s_battery_glyph;
static int s_battery_shown = -2;
static uint8_t s_battery_mode = 255;

static lv_obj_t *s_hint;
static lv_timer_t *s_hint_timer;

static char s_text[SLATE_TIMER_TEXT_MAX];
static bool s_text_overtime;
static bool s_text_valid;

// ---- Hint ----

static void hint_opa_cb(void *var, int32_t value)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void hint_hide_done(lv_anim_t *anim)
{
    lv_obj_set_hidden((lv_obj_t *)anim->var, true);
}

static void hint_timer_cb(lv_timer_t *timer)
{
    lv_timer_pause(timer);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, s_hint);
    lv_anim_set_exec_cb(&anim, hint_opa_cb);
    lv_anim_set_values(&anim, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_duration(&anim, HINT_FADE_MS);
    lv_anim_set_completed_cb(&anim, hint_hide_done);
    lv_anim_start(&anim);
}

// TODO(design): hint style. 13 px MUTED text on BG next to the control, until the
// design pass gives it a look.
void ui_hint_show(const char *text, int32_t anchor_x, int32_t anchor_y, ui_hint_anchor_t anchor,
                  bool rotated, lv_color_t bg, lv_color_t fg)
{
    if (!s_hint) {
        return;
    }
    lv_point_t size;
    lv_text_get_size(&size, text, &slate_font_13, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int32_t w = size.x + 2 * HINT_PAD;
    int32_t h = slate_font_13.line_height + 2 * HINT_PAD;
    w += w & 1;
    h += h & 1;
    int32_t x = anchor == UI_HINT_LEFT ? anchor_x - w : anchor_x - w / 2;
    int32_t y = anchor == UI_HINT_ABOVE ? anchor_y - h
              : anchor == UI_HINT_LEFT ? anchor_y - h / 2 : anchor_y;
    x = LV_CLAMP(0, x, s_layout->width - w);
    y = LV_CLAMP(0, y, s_layout->height - h);

    lv_anim_delete(s_hint, hint_opa_cb);
    lv_obj_set_style_opa(s_hint, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_hint, bg, 0);
    lv_obj_set_style_text_color(s_hint, fg, 0);
    lv_obj_set_style_transform_rotation(s_hint, rotated ? 1800 : 0, 0);
    lv_label_set_text(s_hint, text);
    lv_obj_set_size(s_hint, w, h);
    lv_obj_set_pos(s_hint, x, y);
    lv_obj_set_hidden(s_hint, false);
    lv_timer_set_period(s_hint_timer, UI_HINT_SHOW_MS);
    lv_timer_reset(s_hint_timer);
    lv_timer_resume(s_hint_timer);
}

// ---- Timer text ----

static lv_color_t text_color_of_player0(void)
{
    const slate_player_t *p = counter_player(0);
    return lv_color_hex(slate_color_counter_text(p->bg, p->text));
}

// Pill and menu button on the 1P board sit on the player's color, the hub on BG.
static bool solo_default(void)
{
    const slate_player_t *p = counter_player(0);
    return slate_color_find_preset(p->bg, p->text) == SLATE_PRESET_DEFAULT;
}

static void set_hidden(lv_obj_t *obj, bool hidden)
{
    if (lv_obj_is_hidden(obj) != hidden) {
        lv_obj_set_hidden(obj, hidden);
    }
}

// ---- What the hub shows ----

// The hub's inside is 80 x 40 (84 x 44 less the 2 px border). Timer only: the
// time in the middle. Timer and battery: the time moves up and the battery sits
// under it, centered (13 px text, a 18 x 9 glyph, MUTED). Battery alone: the
// percent in 17 px with an 18 x 10 glyph, BONE, in the middle. Neither: the mark.
// Only a change of that state moves or restyles anything.
#define HUB_BAT_SMALL_GLYPH_W 18
#define HUB_BAT_SMALL_GLYPH_H 9
#define HUB_BAT_BIG_GLYPH_W   18
#define HUB_BAT_BIG_GLYPH_H   10

static void hub_apply(void)
{
    if (!s_hub) {
        return;
    }
    const hub_state_t state = s_hub_time_on ? (s_hub_battery_on ? HUB_TIME_BATTERY : HUB_TIME)
                                            : (s_hub_battery_on ? HUB_BATTERY : HUB_MARK);
    const int key = state | (s_hub_icon_only ? 0x10 : 0);
    if (key == s_hub_state) {
        return;
    }
    s_hub_state = key;
    set_hidden(s_hub_mark, state != HUB_MARK);
    set_hidden(s_hub_label, state != HUB_TIME && state != HUB_TIME_BATTERY);
    set_hidden(s_hub_bat, state != HUB_TIME_BATTERY && state != HUB_BATTERY);
    if (state == HUB_TIME) {
        lv_obj_align(s_hub_label, LV_ALIGN_CENTER, 0, 0);
    } else if (state == HUB_TIME_BATTERY) {
        lv_obj_align(s_hub_label, LV_ALIGN_TOP_MID, 0, 1);
        lv_obj_set_style_text_font(s_hub_bat_label, &slate_font_13, 0);
        lv_obj_set_style_text_color(s_hub_bat_label, UI_COLOR_MUTED, 0);
        lv_obj_set_style_text_color(s_hub_bat_glyph, UI_COLOR_MUTED, 0);
        lv_obj_set_size(s_hub_bat_glyph, HUB_BAT_SMALL_GLYPH_W, HUB_BAT_SMALL_GLYPH_H);
        lv_obj_set_style_pad_column(s_hub_bat, 4, 0);
        lv_obj_align(s_hub_bat, LV_ALIGN_BOTTOM_MID, 0, -1);
    } else if (state == HUB_BATTERY) {
        lv_obj_set_style_text_font(s_hub_bat_label, &slate_font_17, 0);
        lv_obj_set_style_text_color(s_hub_bat_label, UI_COLOR_BONE, 0);
        lv_obj_set_style_text_color(s_hub_bat_glyph, UI_COLOR_BONE, 0);
        // Icon only: the glyph alone, larger.
        lv_obj_set_size(s_hub_bat_glyph, s_hub_icon_only ? 38 : HUB_BAT_BIG_GLYPH_W,
                        s_hub_icon_only ? 18 : HUB_BAT_BIG_GLYPH_H);
        lv_obj_set_style_pad_column(s_hub_bat, 4, 0);
        lv_obj_align(s_hub_bat, LV_ALIGN_CENTER, 0, 0);
    }
}

static void update_timer(uint32_t now_ms)
{
    const slate_timer_t *timer = counter_timer();
    const bool enabled = counter_settings()->timer_enabled;
    const int32_t remaining = slate_timer_remaining_ms(timer, now_ms);
    const bool overtime = remaining < 0;
    char text[SLATE_TIMER_TEXT_MAX];
    slate_timer_format(remaining, text, sizeof(text));
    const bool changed = !s_text_valid || strcmp(text, s_text) != 0 || overtime != s_text_overtime;
    strcpy(s_text, text);
    s_text_overtime = overtime;
    s_text_valid = true;

    if (s_hub) {
        if (enabled && changed) {   // the text first, so the alignment sees its size
            lv_label_set_text(s_hub_label, text);
            lv_obj_set_style_text_color(s_hub_label, overtime ? UI_COLOR_OVERTIME : UI_COLOR_BONE, 0);
        }
        s_hub_time_on = enabled;
        hub_apply();
    }
    if (s_pill) {
        if (enabled) {
            set_hidden(s_pill, false);
            if (changed) {
                lv_label_set_text(s_pill_label, text);
                // The pill is always on black, so its text is BONE whatever the player's colors.
                lv_obj_set_style_text_color(s_pill_label, overtime ? UI_COLOR_OVERTIME : UI_COLOR_BONE, 0);
            }
            const bool running = slate_timer_running(timer);
            if (running != s_glyph_running) {
                s_glyph_running = running;
                lv_obj_invalidate(s_pill_glyph);
            }
        } else {
            set_hidden(s_pill, true);
        }
    }
}

// ---- Battery ----

static void battery_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    const int32_t body_w = w - 3, nub_w = 2, nub_h = 4;
    const lv_color_t color = lv_obj_get_style_text_color(obj, LV_PART_MAIN);

    lv_draw_rect_dsc_t outline;
    lv_draw_rect_dsc_init(&outline);
    outline.bg_opa = LV_OPA_TRANSP;
    outline.border_color = color;
    outline.border_opa = LV_OPA_COVER;
    outline.border_width = 1;
    outline.radius = 2;
    lv_area_t body = { a.x1, a.y1, a.x1 + body_w - 1, a.y2 };
    lv_draw_rect(layer, &outline, &body);

    lv_draw_fill_dsc_t fill;
    lv_draw_fill_dsc_init(&fill);
    fill.color = color;
    lv_area_t nub = { a.x1 + body_w, a.y1 + (h - nub_h) / 2, a.x1 + body_w + nub_w - 1,
                      a.y1 + (h - nub_h) / 2 + nub_h - 1 };
    lv_draw_fill(layer, &fill, &nub);
    const int32_t inner_w = body_w - 4;
    const int32_t level = s_battery_shown < 0 ? 0 : inner_w * LV_MIN(s_battery_shown, 100) / 100;
    if (level > 0) {
        lv_area_t bar = { a.x1 + 2, a.y1 + 2, a.x1 + 2 + level - 1, a.y2 - 2 };
        lv_draw_fill(layer, &fill, &bar);
    }
}

static void update_battery(void)
{
    const uint8_t mode = counter_settings()->battery_display;
    const int percent = battery_percent();
    const bool show = mode != SLATE_BATTERY_DISPLAY_OFF && percent >= 0;
    if (s_hub) {
        s_hub_battery_on = show && s_hub_bat;   // only 3P and 4P have one in the hub
        s_hub_icon_only = mode == SLATE_BATTERY_DISPLAY_ICON;
        hub_apply();
    }
    if (!s_battery && !s_hub_bat) {
        return;
    }
    if (s_battery) {
        set_hidden(s_battery, !show);
    }
    if (!show) {
        return;
    }
    const bool percent_changed = percent != s_battery_shown;
    if (percent_changed) {
        s_battery_shown = percent;
        char text[16];
        snprintf(text, sizeof(text), "%d%%", percent);
        if (s_battery) {
            lv_label_set_text(s_battery_label, text);
            lv_obj_invalidate(s_battery_glyph);
        }
        if (s_hub_bat) {
            lv_label_set_text(s_hub_bat_label, text);
            lv_obj_invalidate(s_hub_bat_glyph);
        }
    }
    if (mode != s_battery_mode) {
        s_battery_mode = mode;
        const bool with_percent = mode == SLATE_BATTERY_DISPLAY_ICON_PERCENT;
        if (s_battery) {
            set_hidden(s_battery_label, !with_percent);
        }
        if (s_hub_bat) {
            set_hidden(s_hub_bat_label, !with_percent);
        }
    }
}

// The percentage and the glyph in a row: 1P top right, 2P on the seam at the far
// right with BG behind it.
static void build_battery(lv_obj_t *screen, bool two_player)
{
    const lv_color_t color = (two_player || solo_default()) ? UI_COLOR_MUTED : text_color_of_player0();
    s_battery = ui_plain(screen);
    lv_obj_set_flex_flow(s_battery, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_battery, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_battery, two_player ? 4 : UI_BATTERY_GAP_1P, 0);
    lv_obj_set_size(s_battery, LV_SIZE_CONTENT, two_player ? 18 : LV_SIZE_CONTENT);
    if (two_player) {
        lv_obj_set_style_bg_color(s_battery, UI_COLOR_BG, 0);
        lv_obj_set_style_bg_opa(s_battery, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(s_battery, 6, 0);
        lv_obj_align(s_battery, LV_ALIGN_TOP_RIGHT, -6, 231);
    } else {
        lv_obj_align(s_battery, LV_ALIGN_TOP_RIGHT, -16, 17);
    }
    s_battery_label = lv_label_create(s_battery);
    lv_obj_remove_style_all(s_battery_label);
    lv_obj_set_style_text_font(s_battery_label, &slate_font_13, 0);
    lv_obj_set_style_text_color(s_battery_label, color, 0);
    lv_obj_set_hidden(s_battery_label, true);

    s_battery_glyph = ui_plain(s_battery);
    lv_obj_set_size(s_battery_glyph, two_player ? 22 : UI_BATTERY_GLYPH_W_1P, two_player ? 11 : 12);
    lv_obj_set_style_text_color(s_battery_glyph, color, 0);   // read back by the draw callback
    lv_obj_add_event_cb(s_battery_glyph, battery_draw, LV_EVENT_DRAW_MAIN, NULL);
    s_battery_shown = -2;
    s_battery_mode = 255;
}

// ---- Hub ----

// Length of the hub outline's centerline, the path the hold progress follows.
#define ARC_LEN 11   // a quarter circle on the 7 px centerline radius
static int32_t hub_path_len(void)
{
    const int32_t w = s_layout->hub.w, h = s_layout->hub.h, r = HUB_RADIUS;
    return 2 * (w - 2 * r) + 2 * (h - 2 * r) + 4 * ARC_LEN;
}

static int32_t take(int32_t *remaining, int32_t len)
{
    const int32_t t = LV_CLAMP(0, *remaining, len);
    *remaining -= t;
    return t;
}

static void hub_draw_progress(lv_event_t *e)
{
    if (s_hub_progress <= 0) {
        return;
    }
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s_hub, &a);
    const int32_t left = a.x1, top = a.y1, right = a.x2 + 1, bottom = a.y2 + 1;
    const int32_t r = HUB_RADIUS, t = HUB_BORDER, cx = (left + right) / 2;
    int32_t rem = s_hub_progress;

    lv_draw_fill_dsc_t fill;
    lv_draw_fill_dsc_init(&fill);
    fill.color = UI_COLOR_VIOLET;
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.color = UI_COLOR_VIOLET;
    arc.width = t;
    arc.radius = r;
    arc.opa = LV_OPA_COVER;

    // Clockwise from the top middle: top right, right side, bottom, left side,
    // top left. Straight parts are filled, corners are arcs.
    int32_t n;
    lv_area_t f;
    n = take(&rem, right - r - cx);
    if (n) { f = (lv_area_t){ cx, top, cx + n - 1, top + t - 1 }; lv_draw_fill(layer, &fill, &f); }
    const struct { int32_t cx, cy, from; } corners[4] = {
        { right - r, top + r, 270 }, { right - r, bottom - r, 0 },
        { left + r, bottom - r, 90 }, { left + r, top + r, 180 } };
    for (int i = 0; i < 4; i++) {
        n = take(&rem, ARC_LEN);
        if (n) {
            arc.center = (lv_point_t){ corners[i].cx, corners[i].cy };
            arc.start_angle = corners[i].from;
            arc.end_angle = corners[i].from + 90 * n / ARC_LEN;
            lv_draw_arc(layer, &arc);
        }
        switch (i) {
        case 0:
            n = take(&rem, bottom - top - 2 * r);
            if (n) { f = (lv_area_t){ right - t, top + r, right - 1, top + r + n - 1 }; lv_draw_fill(layer, &fill, &f); }
            break;
        case 1:
            n = take(&rem, right - left - 2 * r);
            if (n) { f = (lv_area_t){ right - r - n, bottom - t, right - r - 1, bottom - 1 }; lv_draw_fill(layer, &fill, &f); }
            break;
        case 2:
            n = take(&rem, bottom - top - 2 * r);
            if (n) { f = (lv_area_t){ left, bottom - r - n, left + t - 1, bottom - r - 1 }; lv_draw_fill(layer, &fill, &f); }
            break;
        default:
            n = take(&rem, cx - left - r);
            if (n) { f = (lv_area_t){ left + r, top, left + r + n - 1, top + t - 1 }; lv_draw_fill(layer, &fill, &f); }
            break;
        }
    }
}

static void hub_progress_cb(void *var, int32_t value)
{
    s_hub_progress = value;
    lv_obj_invalidate((lv_obj_t *)var);
}

static void hub_progress_stop(void)
{
    lv_anim_delete(s_hub, hub_progress_cb);
    if (s_hub_progress != 0) {
        s_hub_progress = 0;
        lv_obj_invalidate(s_hub);
    }
}

// The opener is the near seat on the side of the press (left or right of the
// hub's center); a hub hold always faces the near seats (slate_layout_hub_opener,
// SPEC section 6).
static const slate_panel_t *opener_panel(int *index)
{
    *index = slate_layout_hub_opener(s_layout, (int16_t)s_hub_press.x, (int16_t)s_hub_press.y);
    if (*index < 0) {
        *index = 0;
    }
    return &s_layout->panel[*index];
}

static void hub_event(lv_event_t *e)
{
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        if (!ui_owner_take(&s_hub_owner)) {
            return;   // the other finger is holding the hub
        }
    } else if (!ui_owner_is(&s_hub_owner)) {
        return;       // an event of the other finger
    }
    switch (code) {
    case LV_EVENT_PRESSED: {
        lv_indev_get_point(lv_indev_active(), &s_hub_press);
        lv_anim_t anim;
        lv_anim_init(&anim);
        lv_anim_set_var(&anim, s_hub);
        lv_anim_set_exec_cb(&anim, hub_progress_cb);
        lv_anim_set_values(&anim, 0, hub_path_len());
        lv_anim_set_duration(&anim, UI_HOLD_MS);
        lv_anim_set_path_cb(&anim, lv_anim_path_linear);
        lv_anim_start(&anim);
        break;
    }
    case LV_EVENT_PRESS_LOST:
        ui_owner_drop(&s_hub_owner);
        hub_progress_stop();
        break;
    case LV_EVENT_RELEASED:
        ui_owner_release(&s_hub_owner);   // it stays the owner for the click events that follow
        hub_progress_stop();
        break;
    case LV_EVENT_SHORT_CLICKED: {
        if (!ui_on_active_screen(s_hub)) {
            break;
        }
        int index;
        const slate_panel_t *p = opener_panel(&index);
        const slate_rect_t *hub = &s_layout->hub;
        const int32_t cx = hub->x + hub->w / 2;
        if (p->rotation == 180) {
            ui_hint_show(HOLD_HUB_TEXT, cx, hub->y - 2, UI_HINT_ABOVE, true, UI_COLOR_BG, UI_COLOR_MUTED);
        } else {
            ui_hint_show(HOLD_HUB_TEXT, cx, hub->y + hub->h + 2, UI_HINT_BELOW, false, UI_COLOR_BG,
                         UI_COLOR_MUTED);
        }
        break;
    }
    case LV_EVENT_LONG_PRESSED: {
        if (!ui_on_active_screen(s_hub)) {
            break;
        }
        int index;
        opener_panel(&index);
        ui_open_ring((uint8_t)index);
        break;
    }
    default:
        break;
    }
}

static void build_hub(lv_obj_t *screen)
{
    const slate_rect_t *r = &s_layout->hub;
    s_hub = ui_plain(screen);
    lv_obj_set_clickable(s_hub, true);
    lv_obj_set_pos(s_hub, r->x, r->y);
    lv_obj_set_size(s_hub, r->w, r->h);
    lv_obj_set_style_bg_color(s_hub, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(s_hub, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s_hub, UI_COLOR_BONE, 0);
    lv_obj_set_style_border_width(s_hub, HUB_BORDER, 0);
    lv_obj_set_style_border_opa(s_hub, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_hub, HUB_RADIUS, 0);

    s_hub_label = lv_label_create(s_hub);
    lv_obj_remove_style_all(s_hub_label);
    lv_obj_set_style_text_font(s_hub_label, &slate_font_17, 0);
    lv_obj_set_style_text_color(s_hub_label, UI_COLOR_BONE, 0);
    lv_obj_align(s_hub_label, LV_ALIGN_CENTER, 0, 0);

    s_hub_mark = logo_create(s_hub, LOGO_WIDTH_MENU);
    lv_obj_align(s_hub_mark, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_hidden(s_hub_mark, true);

    if (s_layout->player_count >= 3) {
        s_hub_bat = ui_plain(s_hub);
        lv_obj_set_size(s_hub_bat, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(s_hub_bat, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(s_hub_bat, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        s_hub_bat_label = lv_label_create(s_hub_bat);
        lv_obj_remove_style_all(s_hub_bat_label);
        lv_obj_set_style_text_font(s_hub_bat_label, &slate_font_13, 0);
        s_hub_bat_glyph = ui_plain(s_hub_bat);
        lv_obj_add_event_cb(s_hub_bat_glyph, battery_draw, LV_EVENT_DRAW_MAIN, NULL);
        lv_obj_set_hidden(s_hub_bat, true);
        s_battery_shown = -2;
        s_battery_mode = 255;
    }
    s_hub_state = -1;
    s_hub_time_on = false;
    s_hub_battery_on = false;
    s_hub_icon_only = false;

    lv_obj_add_event_cb(s_hub, hub_event, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(s_hub, hub_draw_progress, LV_EVENT_DRAW_POST, NULL);
}

// ---- 1P: timer pill and menu button ----

static void glyph_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    lv_draw_fill_dsc_t fill;
    lv_draw_fill_dsc_init(&fill);
    fill.color = UI_COLOR_VIOLET;
    if (s_glyph_running) {
        // Pause: two bars.
        lv_area_t l = { a.x1, a.y1, a.x1 + 2, a.y2 };
        lv_area_t r = { a.x1 + 7, a.y1, a.x1 + 9, a.y2 };
        lv_draw_fill(layer, &fill, &l);
        lv_draw_fill(layer, &fill, &r);
    } else {
        // Play: a triangle.
        lv_draw_triangle_dsc_t tri;
        lv_draw_triangle_dsc_init(&tri);
        tri.color = UI_COLOR_VIOLET;
        tri.opa = LV_OPA_COVER;
        tri.p[0] = (lv_point_precise_t){ a.x1 + 1, a.y1 };
        tri.p[1] = (lv_point_precise_t){ a.x1 + 1, a.y2 + 1 };
        tri.p[2] = (lv_point_precise_t){ a.x1 + GLYPH_W, a.y1 + GLYPH_H / 2 };
        lv_draw_triangle(layer, &tri);
    }
}

static void pill_event(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED && ui_on_active_screen(s_pill)) {
        counter_timer_toggle(lv_tick_get());
        update_timer(lv_tick_get());
    }
}

static void menu_event(lv_event_t *e)
{
    if (!ui_on_active_screen(s_menu)) {
        return;
    }
    if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) {
        ui_open_ring(0);
    } else if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED) {
        const slate_rect_t *m = &s_layout->menu;
        const bool dflt = solo_default();
        ui_hint_show(HOLD_HUB_TEXT, m->x - 4, m->y + m->h / 2, UI_HINT_LEFT, false,
                     lv_color_hex(counter_player(0)->bg), dflt ? UI_COLOR_MUTED : text_color_of_player0());
    }
}

static void build_solo(lv_obj_t *screen)
{
    s_pill = ui_plain(screen);
    lv_obj_set_clickable(s_pill, true);
    lv_obj_set_ext_click_area(s_pill, PILL_EXT);
    lv_obj_set_pos(s_pill, PILL_X, PILL_Y);
    lv_obj_set_size(s_pill, PILL_W, PILL_H);
    lv_obj_set_style_bg_color(s_pill, UI_COLOR_BG, 0);   // solid black: readable on light backgrounds
    lv_obj_set_style_bg_opa(s_pill, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s_pill, UI_COLOR_VIOLET_LINE, 0);
    lv_obj_set_style_border_width(s_pill, 2, 0);
    lv_obj_set_style_border_opa(s_pill, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_pill, PILL_H / 2, 0);
    lv_obj_set_flex_flow(s_pill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_pill, 8, 0);
    s_pill_glyph = ui_plain(s_pill);
    lv_obj_set_size(s_pill_glyph, GLYPH_W, GLYPH_H);
    lv_obj_add_event_cb(s_pill_glyph, glyph_draw, LV_EVENT_DRAW_MAIN, NULL);
    s_pill_label = lv_label_create(s_pill);
    lv_obj_remove_style_all(s_pill_label);
    lv_obj_set_style_text_font(s_pill_label, &slate_font_17, 0);
    lv_obj_add_event_cb(s_pill, pill_event, LV_EVENT_ALL, NULL);

    const slate_rect_t *m = &s_layout->menu;
    s_menu = ui_plain(screen);
    lv_obj_set_clickable(s_menu, true);
    lv_obj_set_pos(s_menu, m->x, m->y);
    lv_obj_set_size(s_menu, m->w, m->h);
    // A solid black rounded rectangle behind the mark (its outline plus 4 px all
    // round, so 52 x 41 with radius 11) keeps it visible on light backgrounds; the
    // 52 x 52 target stays the touch area.
    lv_obj_t *backing = ui_plain(s_menu);
    lv_obj_set_size(backing, MENU_BACK_W, MENU_BACK_H);
    lv_obj_align(backing, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(backing, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(backing, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(backing, MENU_BACK_RADIUS, 0);
    lv_obj_t *mark = logo_create(s_menu, LOGO_WIDTH_MENU);
    lv_obj_align(mark, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(s_menu, menu_event, LV_EVENT_ALL, NULL);
}

// ---- Public ----

void ui_hub_build(lv_obj_t *screen, const slate_layout_t *layout)
{
    s_layout = layout;
    s_text_valid = false;
    s_hub_progress = 0;
    ui_owner_drop(&s_hub_owner);
    if (layout->hub_valid) {
        build_hub(screen);
    }
    if (layout->menu_valid) {
        build_solo(screen);
    }
    if (layout->player_count == 1 || layout->player_count == 2) {
        build_battery(screen, layout->player_count == 2);
    }

    // Last, so it is above everything.
    s_hint = lv_label_create(screen);
    lv_obj_remove_style_all(s_hint);
    lv_obj_set_clickable(s_hint, false);
    lv_obj_set_scrollable(s_hint, false);
    lv_label_set_long_mode(s_hint, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_font(s_hint, &slate_font_13, 0);
    lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_opa(s_hint, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_hint, 3, 0);
    lv_obj_set_style_pad_all(s_hint, HINT_PAD, 0);
    lv_obj_set_style_transform_pivot_x(s_hint, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(s_hint, LV_PCT(50), 0);
    lv_obj_set_hidden(s_hint, true);
    s_hint_timer = lv_timer_create(hint_timer_cb, UI_HINT_SHOW_MS, NULL);
    lv_timer_pause(s_hint_timer);
}

void ui_hub_destroy(void)
{
    if (s_hint_timer) {
        lv_timer_delete(s_hint_timer);
        s_hint_timer = NULL;
    }
    if (s_hub) {
        lv_anim_delete(s_hub, hub_progress_cb);
    }
    ui_owner_drop(&s_hub_owner);
    s_hub = s_hub_label = s_hub_mark = s_hub_bat = s_hub_bat_label = s_hub_bat_glyph = NULL;
    s_pill = s_pill_label = s_pill_glyph = s_menu = NULL;
    s_battery = s_battery_label = s_battery_glyph = NULL;
    s_hint = NULL;
}

void ui_hub_set_dim(bool dim)
{
    lv_obj_t *const parts[] = { s_hub, s_menu, s_pill, s_battery, s_hint };
    for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        if (parts[i]) {
            lv_obj_set_hidden(parts[i], dim);
        }
    }
    if (dim && s_hint_timer) {
        lv_timer_pause(s_hint_timer);
    }
    if (!dim) {
        if (s_hint) {
            lv_obj_set_hidden(s_hint, true);   // never comes back mid-fade
        }
        // The pill and battery show only when the timer and the setting allow.
        s_text_valid = false;
        update_timer(lv_tick_get());
        update_battery();
    }
}

void ui_hub_tick(uint32_t now_ms)
{
    update_timer(now_ms);
    update_battery();
}
