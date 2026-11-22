// Timer card (SPEC section 7, card 12): the big time, its length and the
// start / pause, reset and on / off controls. The time label is the only thing
// the once-a-second tick touches.
#include <stdio.h>
#include <string.h>

#include "counter.h"
#include "slate_timer.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

static lv_obj_t *s_status;
static lv_obj_t *s_time;
static lv_obj_t *s_sub;
static lv_obj_t *s_toggle;     // Pause / Start
static lv_obj_t *s_reset;
static lv_obj_t *s_off;        // Timer off / Timer on
static ui_stepper_t s_stepper;
static char s_time_text[SLATE_TIMER_TEXT_MAX];
static bool s_time_over;

// The time label and the line under it, from the timer now. force rewrites
// the line under it (the length or the on / off state changed).
static void update_time(uint32_t now_ms, bool force)
{
    const bool enabled = counter_settings()->timer_enabled;
    const int32_t remaining = slate_timer_remaining_ms(counter_timer(), now_ms);
    char text[SLATE_TIMER_TEXT_MAX];
    slate_timer_format(remaining, text, sizeof(text));
    const bool over = enabled && remaining < 0;
    if (strcmp(text, s_time_text) != 0) {
        snprintf(s_time_text, sizeof(s_time_text), "%s", text);
        lv_label_set_text(s_time, text);
    }
    if (force || over != s_time_over) {
        s_time_over = over;
        lv_obj_set_style_text_color(s_time, over ? UI_COLOR_OVERTIME : UI_COLOR_BONE, 0);
        char sub[32];
        snprintf(sub, sizeof(sub), "%s %u min", over ? "over" : "left of", counter_settings()->timer_minutes);
        lv_label_set_text(s_sub, sub);
    }
}

// Everything that depends on the settings or the timer state.
static void refresh(void)
{
    const bool enabled = counter_settings()->timer_enabled;
    const bool running = slate_timer_running(counter_timer());
    char text[32];

    lv_label_set_text(s_status, !enabled ? "off" : running ? "running" : "paused");
    ui_button_set_text(s_toggle, running ? "Pause" : "Start");
    ui_button_set_text(s_off, enabled ? "Timer off" : "Timer on");
    ui_button_set_enabled(s_toggle, enabled);
    ui_button_set_enabled(s_reset, enabled);
    lv_obj_set_style_opa(s_time, enabled ? LV_OPA_COVER : LV_OPA_50, 0);

    snprintf(text, sizeof(text), "%u", counter_settings()->timer_minutes);
    ui_stepper_set_value(&s_stepper, text);
    update_time(lv_tick_get(), true);
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    counter_timer_toggle(lv_tick_get());
    refresh();
}

static void reset_cb(lv_event_t *e)
{
    (void)e;
    counter_timer_reset(lv_tick_get());
    refresh();
}

static void off_cb(lv_event_t *e)
{
    (void)e;
    counter_set_timer_enabled(!counter_settings()->timer_enabled, lv_tick_get());
    refresh();
}

static void step_cb(ui_stepper_t *stepper, int dir)
{
    (void)stepper;
    slate_settings_t settings = *counter_settings();
    settings.timer_minutes = slate_settings_step_timer(settings.timer_minutes, dir);
    counter_set_settings(&settings, lv_tick_get());
    refresh();
}

static void tick(ui_card_ctx_t *card, uint32_t now_ms)
{
    (void)card;
    update_time(now_ms, false);
}

static lv_obj_t *button_in_row(lv_obj_t *row, const char *text, ui_btn_style_t style, lv_event_cb_t cb,
                               uint8_t grow)
{
    lv_obj_t *btn = ui_button(row, text, &slate_font_17, style, cb, NULL);
    lv_obj_set_size(btn, 0, 52);
    lv_obj_set_flex_grow(btn, grow);
    return btn;
}

static void footnote(ui_card_ctx_t *card, lv_obj_t *parent)
{
    char text[96];
    if (card->portrait) {
        // A span group wraps mixed-color text as one paragraph; separate
        // labels in a wrapping flex row lose the middle of the sentence at
        // 320 px.
        lv_obj_t *spans = lv_spangroup_create(parent);
        lv_obj_remove_style_all(spans);
        lv_obj_set_width(spans, LV_PCT(100));
        lv_obj_set_height(spans, LV_SIZE_CONTENT);
        lv_obj_set_style_text_font(spans, &slate_font_13, 0);
        lv_obj_set_style_text_color(spans, UI_COLOR_MUTED, 0);
        snprintf(text, sizeof(text), "Counts down from %d min by default (%d\u2013%d). Past zero it counts up as ",
                 SLATE_TIMER_DEFAULT_MINUTES, SLATE_TIMER_MIN_MINUTES, SLATE_TIMER_MAX_MINUTES);
        lv_spangroup_add_span(spans);
        lv_span_set_text(lv_spangroup_get_child(spans, 0), text);
        lv_span_t *over = lv_spangroup_add_span(spans);
        lv_span_set_text(over, "+03:12");
        lv_style_set_text_color(lv_span_get_style(over), UI_COLOR_OVERTIME);
        lv_span_set_text(lv_spangroup_add_span(spans), ", and the hub turns OVERTIME red.");
        lv_spangroup_refresh(spans);
        return;
    }
    lv_obj_t *row = ui_flex(parent, true, 4);
    lv_obj_set_width(row, LV_PCT(100));
    if (!card->portrait) {
        lv_obj_set_height(row, 30);   // two lines of the design's 15 px line box
        lv_obj_set_style_text_line_space(row, -2, 0);
    }
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    snprintf(text, sizeof(text), "Counts down from %d min by default (%d\u2013%d). Past zero it counts up as",
             SLATE_TIMER_DEFAULT_MINUTES, SLATE_TIMER_MIN_MINUTES, SLATE_TIMER_MAX_MINUTES);
    lv_obj_t *a = ui_label(row, text, &slate_font_13, UI_COLOR_MUTED);
    lv_obj_set_style_max_width(a, LV_PCT(100), 0);
    ui_label(row, "+03:12,", &slate_font_13, UI_COLOR_OVERTIME);
    lv_obj_t *c = ui_label(row, "and the hub turns OVERTIME red.", &slate_font_13, UI_COLOR_MUTED);
    lv_obj_set_style_max_width(c, LV_PCT(100), 0);
}

static void build(ui_card_ctx_t *card)
{
    const ui_stepper_cfg_t step = {
        .minus_text = UI_MINUS "5", .plus_text = "+5", .btn_w = 64, .btn_h = 52,
        .btn_font = &slate_font_17, .value_font = &slate_font_28, .unit = "min", .cb = step_cb,
    };
    lv_obj_t *col = ui_card_column(card, 14);
    lv_obj_t *header = ui_card_header(card, col, "Timer");
    s_status = ui_label(header, "", &slate_font_13, UI_COLOR_MUTED);

    if (!card->portrait) {
        lv_obj_t *mid = ui_flex(col, true, 20);
        lv_obj_set_width(mid, LV_PCT(100));
        lv_obj_set_flex_grow(mid, 1);
        lv_obj_set_flex_align(mid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *left = ui_flex(mid, false, 6);
        lv_obj_set_width(left, 200);
        s_time = ui_label(left, "", &slate_font_64, UI_COLOR_BONE);
        lv_obj_set_height(s_time, 64);   // the design's line-height 1
        lv_obj_set_style_translate_y(s_time, UI_BIG_GLYPH_DROP, 0);
        s_sub = ui_label(left, "", &slate_font_13, UI_COLOR_MUTED);
        lv_obj_t *right = ui_flex(mid, false, 8);
        lv_obj_set_flex_grow(right, 1);
        lv_obj_set_height(right, LV_SIZE_CONTENT);
        ui_label(right, "Length", &slate_font_13, UI_COLOR_MUTED);
        ui_stepper_create(&s_stepper, right, &step);
    } else {
        lv_obj_t *left = ui_flex(col, false, 6);
        s_time = ui_label(left, "", &slate_font_64, UI_COLOR_BONE);
        lv_obj_set_height(s_time, 64);   // the design's line-height 1
        lv_obj_set_style_translate_y(s_time, UI_BIG_GLYPH_DROP, 0);
        s_sub = ui_label(left, "", &slate_font_13, UI_COLOR_MUTED);
        lv_obj_t *right = ui_flex(col, false, 8);
        lv_obj_set_width(right, LV_PCT(100));
        ui_label(right, "Length", &slate_font_13, UI_COLOR_MUTED);
        ui_stepper_create(&s_stepper, right, &step);
        lv_obj_t *spacer = ui_plain(col);
        lv_obj_set_size(spacer, 1, 0);
        lv_obj_set_flex_grow(spacer, 1);
    }

    if (!card->portrait) {
        lv_obj_t *row = ui_flex(col, true, 8);
        lv_obj_set_width(row, LV_PCT(100));
        s_toggle = button_in_row(row, "Start", UI_BTN_PRIMARY, toggle_cb, 2);
        s_reset = button_in_row(row, "Reset", UI_BTN_SECONDARY, reset_cb, 1);
        s_off = button_in_row(row, "Timer off", UI_BTN_SECONDARY, off_cb, 1);
    } else {
        s_toggle = ui_button(col, "Start", &slate_font_17, UI_BTN_PRIMARY, toggle_cb, NULL);
        lv_obj_set_size(s_toggle, LV_PCT(100), 52);
        lv_obj_t *row = ui_flex(col, true, 8);
        lv_obj_set_width(row, LV_PCT(100));
        s_reset = button_in_row(row, "Reset", UI_BTN_SECONDARY, reset_cb, 1);
        s_off = button_in_row(row, "Timer off", UI_BTN_SECONDARY, off_cb, 1);
    }
    footnote(card, col);
    s_time_text[0] = 0;
    refresh();
}

const ui_card_def_t UI_CARD_DEF_TIMER = { .name = "timer", .build = build, .tick = tick };
