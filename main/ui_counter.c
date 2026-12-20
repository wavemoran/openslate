// The board: one panel per player drawn in that player's own frame, counting
// by touch (a tap is +/-1, a hold is +/-5 once), the tap flash and the running change.
//
// Panels facing the far side are drawn at 180 degrees. Nothing is rotated as a
// group: every element is its own small object, placed at the screen position
// of its frame rectangle (x' = panel.x + panel.w - x - w, same for y) and
// turned 180 degrees about its own center. A tap therefore redraws only the
// damage number, the running change and the half-panel flash, not the board.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "counter.h"
#include "images/aspect_icons.h"
#include "slate_color.h"
#include "slate_gesture.h"
#include "slate_number.h"
#include "ui.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define CHANGE_SHOW_MS   1500   // the running change stays this long after the last tap
#define CHANGE_FADE_MS   300
#define FLASH_MS         120
#define FLASH_PEAK       64     // out of 255: how far the half is tinted toward the text color
#define POLL_MS          20     // gesture poll: the long press
#define HINT_NAME_TEXT   "Hold to edit"

typedef enum { H_LEFT, H_CENTER, H_RIGHT } halign_t;
typedef enum { V_TOP, V_CENTER } valign_t;

typedef struct {
    const slate_panel_t *panel;
    slate_placement_t pl;
    uint8_t icon_count;
    bool is_default;           // the Default color preset
    lv_color_t bg, text, hint_color, change_color;

    lv_obj_t *bg_obj;
    lv_obj_t *flash;
    lv_obj_t *icon[SLATE_ICON_PICKS];
    lv_obj_t *name;
    lv_obj_t *name_hit;
    slate_rect_t name_hit_rect;   // the name row on the screen
    slate_rect_t name_spot;       // the name's touch target in the player's frame
    bool name_shown;              // the Names setting
    lv_obj_t *change;
    lv_obj_t *hint[2];         // [0] the minus, [1] the plus
    lv_obj_t *damage;
    lv_obj_t *underline;       // the bar under an ambiguous number (6, 9, 66 ...), hidden otherwise
    slate_rect_t underline_at; // where it is in the player's frame (w 0: hidden)

    lv_timer_t *change_timer;
    bool burst_active;
    int16_t burst_net;
    lv_color_t flash_peak;
} seat_t;

// One recognizer per finger (touch device), whichever panel it is on: two
// fingers on different panels or on the same one each count on their own.
typedef struct {
    int seat;                  // the panel it went down on, or -1
    slate_gesture_t gesture;
} finger_t;

static const slate_layout_t *s_layout;
static seat_t s_seat[SLATE_MAX_PLAYERS];
static finger_t s_finger[UI_TOUCH_COUNT];
static lv_timer_t *s_poll;               // runs while any finger is down on a panel
static lv_obj_t *s_seam_obj[SLATE_LAYOUT_MAX_SEAMS];

// ---- Frame to screen ----

static slate_rect_t to_screen(const seat_t *seat, slate_rect_t r)
{
    const slate_panel_t *p = seat->panel;
    if (p->rotation == 180) {
        r.x = (int16_t)(p->w - r.x - r.w);
        r.y = (int16_t)(p->h - r.y - r.h);
    }
    r.x = (int16_t)(r.x + p->x);
    r.y = (int16_t)(r.y + p->y);
    return r;
}

static bool rotated(const seat_t *seat)
{
    return seat->panel->rotation == 180;
}

static void turn_180(lv_obj_t *obj)
{
    lv_obj_set_style_transform_pivot_x(obj, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(obj, LV_PCT(50), 0);
    lv_obj_set_style_transform_rotation(obj, 1800, 0);
}

// Put a label's text at an anchor point given in the player's frame: set the
// text, size the label to it and move it. An exact size (even for a turned
// label, so the pivot is a whole pixel) keeps invalidation to the text's own box.
// A turned label sits a pixel or two lower on the screen than the same text
// upright, because the glyphs are not centered in their line box. These
// nudges (frame pixels, tuned against docs/design/screens) cancel that.
static int16_t nudge(const seat_t *seat, int16_t upright, int16_t turned)
{
    return rotated(seat) ? turned : upright;
}

static void put_text(const seat_t *seat, lv_obj_t *label, const char *text, int16_t ax, int16_t ay,
                     halign_t ha, valign_t va)
{
    const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
    lv_point_t size = { 0, 0 };
    if (text[0]) {
        lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    }
    int16_t w = (int16_t)size.x;
    int16_t h = (int16_t)font->line_height;
    if (rotated(seat)) {
        w = (int16_t)(w + (w & 1));
        h = (int16_t)(h + (h & 1));
    }
    const slate_rect_t r = {
        (int16_t)(ha == H_LEFT ? ax : ha == H_CENTER ? ax - w / 2 : ax - w),
        (int16_t)(va == V_TOP ? ay : ay - h / 2), w, h };
    const slate_rect_t s = to_screen(seat, r);
    // Any spare pixel from the even rounding goes to the outer side of the anchor.
    lv_obj_set_style_text_align(label, ha == H_LEFT ? LV_TEXT_ALIGN_LEFT
                                      : ha == H_CENTER ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_text(label, text);
    lv_obj_set_size(label, w, h);
    lv_obj_set_pos(label, s.x, s.y);
}

static lv_obj_t *add_label(const seat_t *seat, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(lv_obj_get_parent(seat->bg_obj));
    lv_obj_remove_style_all(label);
    lv_obj_set_clickable(label, false);
    lv_obj_set_scrollable(label, false);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    if (rotated(seat)) {
        turn_180(label);
    }
    return label;
}

// ---- Element positions (all in the player's frame) ----

static const lv_font_t *damage_font(const seat_t *seat)
{
    return seat->pl.damage_px >= 236 ? &slate_font_236 : seat->pl.damage_px >= 200 ? &slate_font_200 : &slate_font_88;
}

static int16_t area_height(const seat_t *seat)
{
    return (int16_t)(seat->pl.area_bottom - seat->pl.area_top);
}

// The line under a number that reads as another number upside down (SPEC section 4). It sits
// under the digits as the player sees them: the ink bottom is the line box's baseline plus the
// overshoot of the digits shown (6 and 8 round below it). Only a change moves or hides it.
static void update_underline(seat_t *seat, const char *text, int16_t center_y)
{
    slate_rect_t at = { 0, 0, 0, 0 };
    if (slate_number_rotation_ambiguous(atoi(text))) {
        const lv_font_t *font = lv_obj_get_style_text_font(seat->damage, LV_PART_MAIN);
        int32_t overshoot = 0;
        for (const char *c = text; *c; c++) {
            lv_font_glyph_dsc_t dsc;
            if (lv_font_get_glyph_dsc(font, &dsc, (uint32_t)*c, 0) && -dsc.ofs_y > overshoot) {
                overshoot = -dsc.ofs_y;
            }
        }
        const int16_t ink_bottom = (int16_t)(center_y - font->line_height / 2 + font->line_height - font->base_line + overshoot);
        int16_t thick, gap, top, thick_used;
        slate_underline_metrics(seat->pl.damage_px, &thick, &gap);
        slate_underline_place(ink_bottom, seat->pl.underline_limit, thick, gap, &top, &thick_used);
        const int16_t w = slate_underline_width((int16_t)ui_text_width(font, text));
        at = (slate_rect_t){ (int16_t)((seat->pl.frame_w - w) / 2), top, w, thick_used };
    }
    if (memcmp(&at, &seat->underline_at, sizeof(at)) == 0) {
        return;
    }
    seat->underline_at = at;
    if (at.w == 0) {
        lv_obj_set_hidden(seat->underline, true);
        return;
    }
    const slate_rect_t s = to_screen(seat, at);
    lv_obj_set_pos(seat->underline, s.x, s.y);
    lv_obj_set_size(seat->underline, s.w, s.h);
    lv_obj_set_style_radius(seat->underline, s.h / 2, 0);
    lv_obj_set_hidden(seat->underline, false);
}

static void show_damage(seat_t *seat, uint8_t index)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", counter_game()->damage[index]);
    const int16_t center_y = (int16_t)(seat->pl.area_top + area_height(seat) / 2);
    put_text(seat, seat->damage, text, (int16_t)(seat->pl.frame_w / 2), (int16_t)(center_y + nudge(seat, 0, 1)),
             H_CENTER, V_CENTER);
    update_underline(seat, text, (int16_t)(center_y + nudge(seat, 0, 1)));
}

static void place_hints(seat_t *seat)
{
    const slate_placement_t *pl = &seat->pl;
    const int16_t cy = (int16_t)(pl->area_top + area_height(seat) / 2 + nudge(seat, -2, 0));
    if (counter_counting_mode() == SLATE_COUNT_LEFT_RIGHT) {
        put_text(seat, seat->hint[0], UI_MINUS, pl->hint_inset, cy, H_LEFT, V_CENTER);
        put_text(seat, seat->hint[1], "+", (int16_t)(pl->frame_w - pl->hint_inset), cy, H_RIGHT, V_CENTER);
    } else {
        // Bottom/top: plus in the upper part of the area, minus in the lower, both
        // at the left inset (the center belongs to the damage and the running change).
        put_text(seat, seat->hint[1], "+", pl->hint_inset, (int16_t)(pl->area_top + area_height(seat) / 4),
                 H_LEFT, V_CENTER);
        put_text(seat, seat->hint[0], UI_MINUS, pl->hint_inset,
                 (int16_t)(pl->area_top + area_height(seat) * 3 / 4), H_LEFT, V_CENTER);
    }
}

// The fonts of SLATE_NAME_SIZE_BIG and _MID, tried before 17 px (SPEC section 4): 1P 28 then 22 px,
// 2P 22 px, 3P and 4P none.
static const lv_font_t *big_name_font(void)
{
    return s_layout->player_count == 1 ? &slate_font_28 : s_layout->player_count == 2 ? &slate_font_22 : NULL;
}

static const lv_font_t *mid_name_font(void)
{
    return s_layout->player_count == 1 ? &slate_font_22 : NULL;
}

static void place_name(seat_t *seat, uint8_t index)
{
    char name[SLATE_DISPLAY_NAME_MAX];
    slate_player_display_name(counter_player(index), index, name, sizeof(name));
    const lv_font_t *big = big_name_font();
    const lv_font_t *mid = mid_name_font();
    const int32_t battery_w = s_layout->player_count == 1 ? ui_battery_width_1p(counter_settings()->battery_display) : 0;
    slate_name_fit_t fit;
    slate_layout_name_fit(s_layout, index, seat->icon_count, (int16_t)battery_w,
                          (int16_t)(big ? ui_text_width(big, name) : 0), (int16_t)(mid ? ui_text_width(mid, name) : 0),
                          (int16_t)ui_text_width(&slate_font_17, name),
                          (int16_t)ui_text_width(&slate_font_13, name), &fit);
    ui_name_text_t t;
    ui_name_render(&t, name, "", (slate_name_size_t)fit.size, big, mid, fit.avail_w, false);
    lv_obj_set_style_text_font(seat->name, t.font, 0);

    const bool right = fit.align == SLATE_NAME_RIGHT;
    const int16_t ax = right ? (int16_t)(fit.box.x + fit.box.w) : (int16_t)(fit.box.x + fit.box.w / 2);
    // A smaller font sits in the middle of the 17 px line.
    const int16_t drop = (int16_t)((slate_font_17.line_height - t.font->line_height) / 2);
    const int16_t ay = (int16_t)(fit.box.y + (t.font == &slate_font_17 ? 0 : drop));
    put_text(seat, seat->name, t.text, ax, (int16_t)(ay + nudge(seat, 0, 2)), right ? H_RIGHT : H_CENTER, V_TOP);

    // The name row on the screen (the hint hangs below it), and the touch target around the text.
    const int16_t text_w = (int16_t)ui_text_width(t.font, t.text);
    const slate_rect_t row = { (int16_t)(right ? ax - text_w : ax - text_w / 2), fit.box.y, text_w, fit.box.h };
    seat->name_hit_rect = to_screen(seat, row);
    seat->name_spot = slate_layout_name_hit(&fit, text_w);
    const slate_rect_t hit = to_screen(seat, seat->name_spot);
    lv_obj_set_pos(seat->name_hit, hit.x, hit.y);
    lv_obj_set_size(seat->name_hit, hit.w, hit.h);
    // Names off: no label and no object over the panel, so a tap there counts like
    // anywhere else; a hold on the spot still opens the card (see handle).
    lv_obj_set_hidden(seat->name, !seat->name_shown);
    lv_obj_set_hidden(seat->name_hit, !seat->name_shown);
}

static void place_icons(seat_t *seat, uint8_t index)
{
    const slate_player_t *player = counter_player(index);
    const slate_placement_t *pl = &seat->pl;
    const uint8_t size_index = pl->icon_w >= 40 ? ASPECT_SIZE_40x45
                              : pl->icon_w >= 28 ? ASPECT_SIZE_28x32 : ASPECT_SIZE_16x18;
    for (uint8_t i = 0; i < seat->icon_count; i++) {
        lv_obj_t *img = lv_image_create(lv_obj_get_parent(seat->bg_obj));
        lv_obj_remove_style_all(img);
        lv_obj_set_clickable(img, false);
    lv_obj_set_scrollable(img, false);
        lv_image_set_src(img, aspect_icon(player->icons[i], size_index));
        const slate_rect_t r = { pl->icons.x, (int16_t)(pl->icons.y + i * (pl->icon_h + pl->icon_gap)),
                                 pl->icon_w, pl->icon_h };
        const slate_rect_t s = to_screen(seat, r);
        lv_obj_set_pos(img, s.x, s.y);
        lv_obj_set_size(img, s.w, s.h);
        if (rotated(seat)) {
            lv_image_set_pivot(img, s.w / 2, s.h / 2);
            lv_image_set_rotation(img, 1800);
        }
        seat->icon[i] = img;
    }
}

// ---- Running change ----

static void change_opa_cb(void *var, int32_t value)
{
    lv_obj_set_style_text_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void change_fade_done(lv_anim_t *anim)
{
    lv_obj_set_hidden((lv_obj_t *)anim->var, true);
}

// The burst is over: fade the running change out, then hide it.
static void change_timer_cb(lv_timer_t *timer)
{
    seat_t *seat = lv_timer_get_user_data(timer);
    lv_timer_pause(timer);
    seat->burst_active = false;
    seat->burst_net = 0;
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, seat->change);
    lv_anim_set_exec_cb(&anim, change_opa_cb);
    lv_anim_set_values(&anim, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_duration(&anim, CHANGE_FADE_MS);
    lv_anim_set_completed_cb(&anim, change_fade_done);
    lv_anim_start(&anim);
}

static void show_change(seat_t *seat, int16_t applied)
{
    if (!seat->burst_active) {
        seat->burst_active = true;
        seat->burst_net = 0;
    }
    seat->burst_net = (int16_t)(seat->burst_net + applied);
    lv_anim_delete(seat->change, change_opa_cb);
    lv_obj_set_style_text_opa(seat->change, LV_OPA_COVER, 0);
    if (seat->burst_net == 0) {
        lv_obj_set_hidden(seat->change, true);   // net no change
    } else {
        char text[16];
        snprintf(text, sizeof(text), seat->burst_net > 0 ? "+%d" : UI_MINUS "%d",
                 seat->burst_net > 0 ? seat->burst_net : -seat->burst_net);
        put_text(seat, seat->change, text, (int16_t)(seat->pl.frame_w / 2), (int16_t)(seat->pl.change_top + nudge(seat, 0, 1)), H_CENTER, V_TOP);
        lv_obj_set_hidden(seat->change, false);
    }
    lv_timer_reset(seat->change_timer);
    lv_timer_resume(seat->change_timer);
}

// ---- Tap flash ----

static void flash_cb(void *var, int32_t value)
{
    seat_t *seat = var;
    // A solid color between the panel's and the peak tint: no alpha on the pixels.
    lv_obj_set_style_bg_color(seat->flash, lv_color_mix(seat->flash_peak, seat->bg, (uint8_t)value), 0);
}

static void flash_done(lv_anim_t *anim)
{
    seat_t *seat = anim->var;
    lv_obj_set_hidden(seat->flash, true);
}

// Tint the half that counted (plus or minus) toward the text color, fading back
// to the panel color. A new tap restarts it.
static void start_flash(seat_t *seat, bool plus)
{
    const slate_placement_t *pl = &seat->pl;
    slate_rect_t half;
    if (counter_counting_mode() == SLATE_COUNT_LEFT_RIGHT) {
        const int16_t left = (int16_t)(pl->frame_w / 2);
        half = plus ? (slate_rect_t){ left, 0, (int16_t)(pl->frame_w - left), pl->frame_h }
                    : (slate_rect_t){ 0, 0, left, pl->frame_h };
    } else {
        const int16_t top = (int16_t)(pl->frame_h / 2);
        half = plus ? (slate_rect_t){ 0, 0, pl->frame_w, top }
                    : (slate_rect_t){ 0, top, pl->frame_w, (int16_t)(pl->frame_h - top) };
    }
    const slate_rect_t s = to_screen(seat, half);
    lv_obj_set_pos(seat->flash, s.x, s.y);
    lv_obj_set_size(seat->flash, s.w, s.h);
    lv_obj_set_hidden(seat->flash, false);

    lv_anim_delete(seat, flash_cb);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, seat);
    lv_anim_set_exec_cb(&anim, flash_cb);
    lv_anim_set_values(&anim, FLASH_PEAK, 0);
    lv_anim_set_duration(&anim, FLASH_MS);
    lv_anim_set_completed_cb(&anim, flash_done);
    lv_anim_start(&anim);
}

// ---- Counting ----

static void apply(uint8_t index, int16_t delta)
{
    seat_t *seat = &s_seat[index];
    const int16_t applied = counter_adjust(index, delta, lv_tick_get());
    start_flash(seat, delta > 0);
    if (applied != 0) {
        show_damage(seat, index);
        show_change(seat, applied);
    }
}

static void handle(uint8_t index, const slate_gesture_event_t *ev)
{
    if (ev->type == SLATE_GESTURE_NONE) {
        return;
    }
    seat_t *seat = &s_seat[index];
    if (slate_layout_hold_opens_card(seat->name_shown, ev->type == SLATE_GESTURE_LONG_PRESS, ev->x, ev->y,
                                     &seat->name_spot) &&
        ui_on_active_screen(seat->bg_obj)) {
        ui_open_player_card(index);   // names off: the hold on the name's spot, not a +/-5
        return;
    }
    const slate_placement_t *pl = &seat->pl;
    const int16_t delta = slate_counting_delta(counter_counting_mode(), ev, pl->frame_w, pl->frame_h);
    if (delta != 0) {
        apply(index, delta);
    }
}

static void feed(finger_t *finger, bool pressed, const lv_point_t *p)
{
    int16_t lx, ly, lw, lh;
    if (!slate_layout_to_local(s_layout, (uint8_t)finger->seat, (int16_t)p->x, (int16_t)p->y, &lx, &ly, &lw, &lh)) {
        return;
    }
    const slate_gesture_event_t ev = slate_gesture_feed(&finger->gesture, pressed, lx, ly, lv_tick_get());
    handle((uint8_t)finger->seat, &ev);
}

static bool any_active(void)
{
    for (int i = 0; i < UI_TOUCH_COUNT; i++) {
        if (s_finger[i].seat >= 0) {
            return true;
        }
    }
    return false;
}

static void poll_cb(lv_timer_t *timer)
{
    (void)timer;
    for (int i = 0; i < UI_TOUCH_COUNT; i++) {
        if (s_finger[i].seat >= 0) {
            const slate_gesture_event_t ev = slate_gesture_poll(&s_finger[i].gesture, lv_tick_get());
            handle((uint8_t)s_finger[i].seat, &ev);
        }
    }
}

static void release(finger_t *finger, const lv_point_t *p)
{
    if (finger->seat >= 0) {
        feed(finger, false, p);   // the tap, or the hold if its time came between two polls
        finger->seat = -1;
        if (!any_active()) {
            lv_timer_pause(s_poll);
        }
    }
}

// The full-screen pad under everything: the hub, pill, menu button and names
// are objects above it, so touches on them never reach it. Both fingers (touch
// devices) share it; each has its own recognizer.
static void pad_event(lv_event_t *e)
{
    const int index = ui_finger_index();
    if (index < 0) {
        return;
    }
    finger_t *finger = &s_finger[index];
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED: {
        finger->seat = -1;   // a press that never got its release is dropped
        const bool idle = !any_active();
        finger->seat = slate_layout_hit(s_layout, (int16_t)p.x, (int16_t)p.y);   // seams, empty seat: -1
        if (finger->seat >= 0) {
            slate_gesture_reset(&finger->gesture);
            if (idle) {
                lv_timer_reset(s_poll);
            }
            lv_timer_resume(s_poll);
            feed(finger, true, &p);
        }
        break;
    }
    case LV_EVENT_PRESSING:
        if (finger->seat >= 0) {
            feed(finger, true, &p);
        }
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        release(finger, &p);
        break;
    default:
        break;
    }
}

// ---- Name: tap shows a hint, hold opens the card ----

static void name_event(lv_event_t *e)
{
    seat_t *seat = lv_event_get_user_data(e);
    const uint8_t index = (uint8_t)(seat - s_seat);
    if (!ui_on_active_screen(seat->name_hit)) {
        return;   // a card or the ring took the screen while this finger was down
    }
    if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) {
        ui_open_player_card(index);
    } else if (lv_event_get_code(e) == LV_EVENT_SHORT_CLICKED) {
        // Just below the name as the player sees it: BELOW on an upright panel,
        // ABOVE on a turned one.
        const bool turned = rotated(seat);
        const slate_rect_t *hit = &seat->name_hit_rect;
        ui_hint_show(HINT_NAME_TEXT, hit->x + hit->w / 2, turned ? hit->y - 1 : hit->y + hit->h + 1,
                     turned ? UI_HINT_ABOVE : UI_HINT_BELOW, turned, seat->bg, seat->hint_color);
    }
}

// ---- Build ----

static void build_seat(lv_obj_t *screen, uint8_t index)
{
    seat_t *seat = &s_seat[index];
    memset(seat, 0, sizeof(*seat));
    const slate_player_t *player = counter_player(index);
    seat->panel = &s_layout->panel[index];
    seat->name_shown = counter_settings()->names_shown;
    seat->icon_count = slate_player_icon_count(player);
    slate_layout_panel_placement(s_layout, index, seat->icon_count, &seat->pl);

    seat->is_default = slate_color_find_preset(player->bg, player->text) == SLATE_PRESET_DEFAULT;
    seat->bg = lv_color_hex(player->bg);
    seat->text = lv_color_hex(slate_color_counter_text(player->bg, player->text));
    seat->hint_color = seat->is_default ? UI_COLOR_MUTED : seat->text;
    seat->change_color = seat->is_default ? UI_COLOR_AMBER : seat->text;
    seat->flash_peak = seat->text;

    seat->bg_obj = ui_plain(screen);
    lv_obj_set_pos(seat->bg_obj, seat->panel->x, seat->panel->y);
    lv_obj_set_size(seat->bg_obj, seat->panel->w, seat->panel->h);
    lv_obj_set_style_bg_color(seat->bg_obj, seat->bg, 0);
    lv_obj_set_style_bg_opa(seat->bg_obj, LV_OPA_COVER, 0);

    seat->flash = ui_plain(screen);
    lv_obj_set_style_bg_opa(seat->flash, LV_OPA_COVER, 0);
    lv_obj_set_hidden(seat->flash, true);

    place_icons(seat, index);

    seat->name = add_label(seat, &slate_font_17, seat->text);
    seat->hint[0] = add_label(seat, &slate_font_28, seat->hint_color);
    seat->hint[1] = add_label(seat, &slate_font_28, seat->hint_color);
    seat->change = add_label(seat, &slate_font_28, seat->change_color);
    lv_obj_set_hidden(seat->change, true);
    seat->damage = add_label(seat, damage_font(seat), seat->text);
    seat->underline = ui_plain(screen);   // the number's color, no alpha
    lv_obj_set_style_bg_color(seat->underline, seat->text, 0);
    lv_obj_set_style_bg_opa(seat->underline, LV_OPA_COVER, 0);
    lv_obj_set_hidden(seat->underline, true);

    seat->name_hit = ui_plain(screen);
    lv_obj_set_clickable(seat->name_hit, true);
    lv_obj_add_event_cb(seat->name_hit, name_event, LV_EVENT_ALL, seat);

    place_name(seat, index);
    place_hints(seat);
    show_damage(seat, index);

    seat->change_timer = lv_timer_create(change_timer_cb, CHANGE_SHOW_MS, seat);
    lv_timer_pause(seat->change_timer);
}

void ui_counter_build(lv_obj_t *screen, const slate_layout_t *layout)
{
    s_layout = layout;
    slate_gesture_config_t cfg;
    slate_gesture_config_defaults(&cfg);
    cfg.long_press_ms = UI_HOLD_MS;
    for (int i = 0; i < UI_TOUCH_COUNT; i++) {
        s_finger[i].seat = -1;
        slate_gesture_init(&s_finger[i].gesture, &cfg);
    }

    // The pad is first, so it is under everything.
    lv_obj_t *pad = ui_plain(screen);
    lv_obj_set_clickable(pad, true);
    lv_obj_set_size(pad, layout->width, layout->height);
    lv_obj_add_event_cb(pad, pad_event, LV_EVENT_ALL, NULL);
    s_poll = lv_timer_create(poll_cb, POLL_MS, NULL);
    lv_timer_pause(s_poll);

    // Panels first (background and flash), then each seat's elements; the empty
    // seat in 3P stays the screen's black.
    for (uint8_t i = 0; i < layout->player_count; i++) {
        build_seat(screen, i);
    }
    for (uint8_t i = 0; i < layout->seam_count; i++) {
        lv_obj_t *seam = ui_plain(screen);
        lv_obj_set_pos(seam, layout->seam[i].x, layout->seam[i].y);
        lv_obj_set_size(seam, layout->seam[i].w, layout->seam[i].h);
        lv_obj_set_style_bg_color(seam, UI_COLOR_AMBER, 0);
        lv_obj_set_style_bg_opa(seam, LV_OPA_COVER, 0);
        s_seam_obj[i] = seam;
    }
}

// ---- Dim (behind the ring menu) ----

// Forget every press in progress (nothing counts) and stop the poll.
static void drop_fingers(void)
{
    for (int i = 0; i < UI_TOUCH_COUNT; i++) {
        s_finger[i].seat = -1;
    }
    if (s_poll) {
        lv_timer_pause(s_poll);
    }
}

void ui_counter_set_dim(bool dim)
{
    for (uint8_t i = 0; i < s_layout->player_count; i++) {
        seat_t *seat = &s_seat[i];
        // Nothing animated or running carries over: the flash and the running change end now.
        lv_anim_delete(seat, flash_cb);
        lv_anim_delete(seat->change, change_opa_cb);
        lv_timer_pause(seat->change_timer);
        seat->burst_active = false;
        seat->burst_net = 0;
        lv_obj_set_hidden(seat->flash, true);
        lv_obj_set_hidden(seat->change, true);
        lv_obj_set_style_text_opa(seat->change, LV_OPA_COVER, 0);

        lv_obj_t *const parts[] = { seat->bg_obj, seat->hint[0], seat->hint[1],
                                    seat->icon[0], seat->icon[1], seat->icon[2] };
        for (size_t k = 0; k < sizeof(parts) / sizeof(parts[0]); k++) {
            if (parts[k]) {
                lv_obj_set_hidden(parts[k], dim);
            }
        }
        lv_obj_set_hidden(seat->name, dim || !seat->name_shown);
        lv_obj_set_style_text_color(seat->damage, dim ? UI_COLOR_DIM_NUMBER : seat->text, 0);
        lv_obj_set_style_bg_color(seat->underline, dim ? UI_COLOR_DIM_NUMBER : seat->text, 0);
    }
    for (uint8_t i = 0; i < s_layout->seam_count; i++) {
        lv_obj_set_style_bg_color(s_seam_obj[i], dim ? UI_COLOR_DIM_SEAM : UI_COLOR_AMBER, 0);
    }
    // A press in progress is dropped (not counted): its PRESS_LOST finds no seat.
    drop_fingers();
}

bool ui_counter_underline_shown(uint8_t seat)
{
    return seat < SLATE_MAX_PLAYERS && s_seat[seat].underline && !lv_obj_is_hidden(s_seat[seat].underline);
}

void ui_counter_destroy(void)
{
    // The objects go with their screen; the timers are ours.
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        if (s_seat[i].change_timer) {
            lv_timer_delete(s_seat[i].change_timer);
        }
        lv_anim_delete(&s_seat[i], flash_cb);
    }
    if (s_poll) {
        lv_timer_delete(s_poll);
        s_poll = NULL;
    }
    memset(s_seat, 0, sizeof(s_seat));
    drop_fingers();
}
