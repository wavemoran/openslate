// The two screens shown while the device is (about to be) off: hold to power
// off (SPEC card 17) and charging (card 18). Both are overlays: a screen of
// their own over whatever was showing, which comes back when they end.
#include <stdio.h>

#include "counter.h"
#include "logo.h"
#include "orientation.h"
#include "slate_charge_mode.h"
#include "ui.h"
#include "ui_card.h"
#include "ui_internal.h"
#include "ui_theme.h"

// ---- Hold to power off ----

#define RING_BOX    150
#define RING_ARC    144    // outer diameter: radius 68 + half the 8 px stroke
#define RING_STROKE 8
#define ARC_RANGE   1000

static lv_obj_t *s_off_screen;
static lv_obj_t *s_off_arc;

static void seam_rect(lv_obj_t *screen, const slate_rect_t *r)
{
    lv_obj_t *seam = ui_plain(screen);
    lv_obj_set_pos(seam, r->x, r->y);
    lv_obj_set_size(seam, r->w, r->h);
    lv_obj_set_style_bg_color(seam, UI_COLOR_DIM_SEAM, 0);
    lv_obj_set_style_bg_opa(seam, LV_OPA_COVER, 0);
}

void ui_power_off_show(float progress)
{
    if (!s_off_screen) {
        lv_obj_t *screen = ui_overlay_new(BOARD_POWER_EDGE_ROTATION);
        s_off_screen = screen;
        const int32_t w = lv_display_get_horizontal_resolution(NULL);
        const int32_t h = lv_display_get_vertical_resolution(NULL);

        // The dimmed board behind (its seams), when the board has the same shape.
        const slate_layout_t *layout = ui_board_layout();
        if (layout->width == w && layout->height == h) {
            for (int i = 0; i < layout->seam_count; i++) {
                seam_rect(screen, &layout->seam[i]);
            }
        }
        // A black block in the middle keeps the text off the seams.
        lv_obj_t *block = ui_plain(screen);
        lv_obj_set_size(block, 240, 280);
        lv_obj_center(block);
        lv_obj_set_style_bg_color(block, UI_COLOR_BG, 0);
        lv_obj_set_style_bg_opa(block, LV_OPA_COVER, 0);
        lv_obj_set_flex_flow(block, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(block, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(block, 15, 0);
        lv_obj_set_style_pad_top(block, 2, 0);   // the design puts the ring a pixel lower

        lv_obj_t *box = ui_plain(block);
        lv_obj_set_size(box, RING_BOX, RING_BOX);
        s_off_arc = lv_arc_create(box);
        lv_obj_remove_style_all(s_off_arc);
        lv_obj_set_clickable(s_off_arc, false);
        lv_obj_set_size(s_off_arc, RING_ARC, RING_ARC);
        lv_obj_center(s_off_arc);
        lv_arc_set_rotation(s_off_arc, 270);   // starts at the top
        lv_arc_set_bg_angles(s_off_arc, 0, 360);
        lv_arc_set_range(s_off_arc, 0, ARC_RANGE);
        lv_obj_set_style_arc_width(s_off_arc, RING_STROKE, LV_PART_MAIN);
        lv_obj_set_style_arc_color(s_off_arc, UI_COLOR_LINE, LV_PART_MAIN);
        lv_obj_set_style_arc_width(s_off_arc, RING_STROKE, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(s_off_arc, UI_COLOR_VIOLET, LV_PART_INDICATOR);
        lv_obj_t *mark = logo_create(box, 56);
        lv_obj_center(mark);

        lv_obj_t *line1 = ui_label(block, "Keep holding to turn off", &slate_font_17, UI_COLOR_BONE);
        (void)line1;
        ui_label(block, "Let go to cancel", &slate_font_13, UI_COLOR_MUTED);
        ui_overlay_show(screen);
    }
    if (progress < 0) progress = 0;
    if (progress > 1) progress = 1;
    lv_arc_set_value(s_off_arc, (int32_t)(progress * ARC_RANGE));
}

void ui_power_off_hide(void)
{
    if (s_off_screen) {
        ui_overlay_end(s_off_screen);
        s_off_screen = s_off_arc = NULL;
    }
}

// ---- Charging ----

#define BATT_W        180
#define BATT_H        84
#define SEGMENTS      5
#define SEG_PERCENT   20
// The 64 px font draws its glyphs at the top of the 64 px box; the design's line-height 1
// centers them (10 px lower). The word 'charging' shares the number's baseline.
#define UI_CHARGING_WORD_DY  (-7)   // measured against the design

static lv_obj_t *s_chg_screen;
static lv_obj_t *s_chg_battery;
static lv_obj_t *s_chg_text;
static lv_obj_t *s_chg_word;
static lv_timer_t *s_chg_timer;
static int s_chg_filled;       // full segments
static bool s_chg_charging;    // the state is "charging": the next segment blinks
static bool s_chg_blink_on;    // the next segment is lit this second

static lv_area_t segment_area(int i)   // in the battery object's coordinates
{
    const int32_t x = 12 + 31 * i;
    return (lv_area_t){ x, 12, x + 25, 71 };
}

static void battery_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);

    lv_draw_rect_dsc_t body;
    lv_draw_rect_dsc_init(&body);
    body.bg_opa = LV_OPA_TRANSP;
    body.border_color = UI_COLOR_LINE_STRONG;
    body.border_opa = LV_OPA_COVER;
    body.border_width = 3;
    body.radius = 9;
    const lv_area_t outline = { a.x1 + 1, a.y1 + 1, a.x1 + 166, a.y1 + 82 };
    lv_draw_rect(layer, &body, &outline);

    lv_draw_rect_dsc_t cap;
    lv_draw_rect_dsc_init(&cap);
    cap.bg_color = UI_COLOR_LINE_STRONG;
    cap.bg_opa = LV_OPA_COVER;
    cap.radius = 2;
    const lv_area_t nub = { a.x1 + 168, a.y1 + 28, a.x1 + 176, a.y1 + 55 };
    lv_draw_rect(layer, &cap, &nub);

    for (int i = 0; i < SEGMENTS; i++) {
        const bool lit = i < s_chg_filled || (i == s_chg_filled && s_chg_charging && s_chg_blink_on);
        lv_draw_rect_dsc_t seg;
        lv_draw_rect_dsc_init(&seg);
        seg.bg_color = lit ? UI_COLOR_VIOLET : UI_COLOR_VIOLET_PRESSED;
        seg.bg_opa = LV_OPA_COVER;
        seg.radius = 2;
        const lv_area_t rel = segment_area(i);
        const lv_area_t area = { a.x1 + rel.x1, a.y1 + rel.y1, a.x1 + rel.x2, a.y1 + rel.y2 };
        lv_draw_rect(layer, &seg, &area);
    }
}

// Once a second: the next segment toggles. Only that segment is invalidated.
static void blink_cb(lv_timer_t *timer)
{
    (void)timer;
    s_chg_blink_on = !s_chg_blink_on;
    if (s_chg_charging && s_chg_filled < SEGMENTS) {
        lv_area_t area = segment_area(s_chg_filled);
        lv_obj_invalidate_area(s_chg_battery, &area);
    }
}

void ui_charging_show(int percent, bool charging)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    if (!s_chg_screen) {
        lv_obj_t *screen = ui_overlay_new(BOARD_LANDSCAPE_ROTATION);
        s_chg_screen = screen;
        s_chg_blink_on = false;

        lv_obj_t *col = ui_plain(screen);
        lv_obj_set_size(col, LV_PCT(100), LV_PCT(100));
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(col, 18, 0);

        s_chg_battery = ui_plain(col);
        lv_obj_set_size(s_chg_battery, BATT_W, BATT_H);
        lv_obj_add_event_cb(s_chg_battery, battery_draw, LV_EVENT_DRAW_MAIN, NULL);

        lv_obj_t *row = ui_flex(col, true, 10);
        lv_obj_set_height(row, 64);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER);
        s_chg_text = ui_label(row, "", &slate_font_64, UI_COLOR_BONE);
        lv_obj_set_height(s_chg_text, 64);   // the design's line-height 1
        lv_obj_set_style_translate_y(s_chg_text, UI_BIG_GLYPH_DROP, 0);
        s_chg_word = ui_label(row, "charging", &slate_font_13, UI_COLOR_MUTED);
        // Same baseline as the big number.
        lv_obj_set_style_translate_y(s_chg_word, UI_CHARGING_WORD_DY, 0);

        s_chg_timer = lv_timer_create(blink_cb, 1000, NULL);
        ui_overlay_show(screen);
        ui_apply_brightness(UI_CHARGING_BRIGHTNESS);
    }
    char text[8];
    snprintf(text, sizeof(text), "%d%%", percent);
    lv_label_set_text(s_chg_text, text);
    s_chg_filled = percent / SEG_PERCENT;
    // The wording for "charged" and "plugged in" is not in the design (owner's
    // brief 2026-12-19): both keep the percent and do not blink.
    const slate_charge_state_t state = slate_charge_state(percent, charging);
    s_chg_charging = state == SLATE_CHARGE_STATE_CHARGING;
    lv_label_set_text(s_chg_word, state == SLATE_CHARGE_STATE_CHARGING ? "charging"
                                  : state == SLATE_CHARGE_STATE_CHARGED ? "charged" : "plugged in");
    lv_obj_invalidate(s_chg_battery);
}

void ui_charging_hide(void)
{
    if (s_chg_screen) {
        lv_timer_delete(s_chg_timer);
        ui_overlay_end(s_chg_screen);
        s_chg_screen = s_chg_battery = s_chg_text = s_chg_word = NULL;
        s_chg_timer = NULL;
        if (ui_is_started()) {   // otherwise there is no saved setting to go back to yet
            ui_apply_brightness(counter_settings()->brightness);
        }
    }
}
