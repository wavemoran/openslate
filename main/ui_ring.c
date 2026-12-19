// The ring menu (SPEC section 6): a 300 px ring in the middle of the screen over
// the dimmed board, six sectors around a "Close" center.
//
// Facing: the ring faces its opener, 0 degrees for a near seat and 180 for a far
// one. The ring is laid out once in its own frame (origin at its top-left as the
// opener sees it, History at the top). A far ring is that frame turned 180 degrees
// about the ring's center, which is also the screen's center: every point and
// rectangle maps by x' = 300 - x, y' = 300 - y, so the sector order turns as a
// whole. Each label is its own object turned 180 degrees about its own center
// (even sizes), as on the board.
//
// Drawing is one object (the disc, the pressed sector, the dividers, the center
// outline) with one draw callback, plus a label object per text line and the
// mark. Pressing a sector invalidates only that sector's bounding box.
// Everything sits under a full-screen blocker that takes the touches: it is
// what the ring is built on, and deleting it deletes the ring.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "battery.h"
#include "counter.h"
#include "logo.h"
#include "slate_timer.h"
#include "ui.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define RING_SIZE       300
#define RING_R          150            // outer radius, border included
#define RING_BORDER     2
#define CENTER_R        46
#define SECTORS         6
#define LABEL_W         110
#define NAME_DY         0              // name line top, from the label box top
#define VALUE_DY        20             // value line top, from the label box top
#define MARK_TOP        129            // the mark's top in the ring frame
#define FAR_NUDGE       (-1)            // pixels, tuned against the upright ring
#define CLOSE_TOP       163            // "Close" top in the ring frame

typedef enum { REG_CENTER = SECTORS, REG_OUTSIDE, REG_NONE } region_t;

typedef struct {
    const char *name;
    int16_t x, y;                      // label box top-left in the ring frame (110 wide)
    ui_card_t card;
} sector_t;

// Clockwise from the top; sector i spans 60 * i - 30 .. 60 * i + 30 degrees
// clockwise from the top.
static const sector_t SECTOR[SECTORS] = {
    { "History",    95,  28, UI_CARD_HISTORY },
    { "Timer",     181,  78, UI_CARD_TIMER },
    { "Game setup", 181, 180, UI_CARD_GAME_SETUP },
    { "Settings",   95, 230, UI_CARD_SETTINGS },
    { "Players",     9, 180, UI_CARD_PLAYERS },
    { "Reset",       9,  78, UI_CARD_RESET },
};

static const slate_layout_t *s_layout;
static lv_obj_t *s_blocker;            // NULL: the ring is closed
static lv_obj_t *s_disc;
static lv_obj_t *s_value[SECTORS];
static lv_point_t s_origin;            // the ring's top-left on the screen
static bool s_far;
static uint8_t s_opener;
static int s_press = REG_NONE;         // region the finger went down in
static int s_hot = REG_NONE;           // region it is in now
static ui_owner_t s_owner;             // the finger that is pressing the ring
#define VALUE_MAX       32
static char s_timer_text[VALUE_MAX];

// ---- Frames ----

// A screen point in the ring's frame, in pixels (float, at the pixel's center).
static void to_frame(int32_t px, int32_t py, float *fx, float *fy)
{
    *fx = (float)(px - s_origin.x) + 0.5f;
    *fy = (float)(py - s_origin.y) + 0.5f;
    if (s_far) {
        *fx = RING_SIZE - *fx;
        *fy = RING_SIZE - *fy;
    }
}

// A ring-frame coordinate pair to the object's own coordinates (what the draw
// callback and the labels use): the turn about the ring's center.
static int32_t turn_x(int32_t x) { return s_far ? RING_SIZE - x : x; }
static int32_t turn_y(int32_t y) { return s_far ? RING_SIZE - y : y; }

static int region_at(int32_t px, int32_t py)
{
    float fx, fy;
    to_frame(px, py, &fx, &fy);
    const float dx = fx - RING_SIZE / 2, dy = fy - RING_SIZE / 2;
    const float r2 = dx * dx + dy * dy;
    if (r2 < (float)(CENTER_R * CENTER_R)) {
        return REG_CENTER;
    }
    if (r2 >= (float)(RING_R * RING_R)) {
        return REG_OUTSIDE;
    }
    float deg = atan2f(dx, -dy) * (180.0f / (float)M_PI);   // clockwise from the top
    deg += 30.0f;
    if (deg < 0) {
        deg += 360.0f;
    }
    int sector = (int)(deg / 60.0f);
    return sector >= SECTORS ? SECTORS - 1 : sector;
}

// ---- Drawing ----

static void point_on(lv_point_t *out, const lv_area_t *a, float deg, float radius)
{
    const float rad = deg * (float)M_PI / 180.0f;
    const int32_t x = RING_SIZE / 2 + (int32_t)lroundf(radius * sinf(rad));
    const int32_t y = RING_SIZE / 2 - (int32_t)lroundf(radius * cosf(rad));
    out->x = a->x1 + turn_x(x);
    out->y = a->y1 + turn_y(y);
}

static void disc_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);

    // The disc and its outline.
    lv_draw_rect_dsc_t disc;
    lv_draw_rect_dsc_init(&disc);
    disc.bg_color = UI_COLOR_BG;
    disc.bg_opa = LV_OPA_COVER;
    disc.border_color = UI_COLOR_LINE_STRONG;
    disc.border_opa = LV_OPA_COVER;
    disc.border_width = RING_BORDER;
    disc.radius = LV_RADIUS_CIRCLE;
    lv_draw_rect(layer, &disc, &a);

    // The pressed sector: a pie, solid.
    if (s_press >= 0 && s_press < SECTORS && s_hot == s_press) {
        lv_draw_arc_dsc_t arc;
        lv_draw_arc_dsc_init(&arc);
        arc.color = UI_COLOR_VIOLET_PRESSED;
        arc.opa = LV_OPA_COVER;
        arc.width = RING_R - RING_BORDER;
        arc.radius = RING_R - RING_BORDER;
        arc.center.x = a.x1 + RING_SIZE / 2;
        arc.center.y = a.y1 + RING_SIZE / 2;
        // Screen angles run clockwise from 3 o'clock; the top is 270. A far ring is turned 180.
        const int start = 240 + 60 * s_press + (s_far ? 180 : 0);
        arc.start_angle = (lv_value_precise_t)(start % 360);
        arc.end_angle = (lv_value_precise_t)((start + 60) % 360);
        lv_draw_arc(layer, &arc);
    }

    // Dividers, from the center outline to the rim.
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = UI_COLOR_LINE_STRONG;
    line.opa = LV_OPA_COVER;
    line.width = RING_BORDER;
    for (int i = 0; i < SECTORS; i++) {
        lv_point_t p1, p2;
        point_on(&p1, &a, 60.0f * (float)i + 30.0f, CENTER_R + 2);
        point_on(&p2, &a, 60.0f * (float)i + 30.0f, RING_R - 1);
        line.p1.x = p1.x; line.p1.y = p1.y;
        line.p2.x = p2.x; line.p2.y = p2.y;
        lv_draw_line(layer, &line);
    }

    // The center.
    lv_draw_rect_dsc_t center;
    lv_draw_rect_dsc_init(&center);
    center.bg_color = UI_COLOR_BG;
    center.bg_opa = LV_OPA_COVER;
    center.border_color = UI_COLOR_VIOLET_LINE;
    center.border_opa = LV_OPA_COVER;
    center.border_width = RING_BORDER;
    center.radius = LV_RADIUS_CIRCLE;
    const lv_area_t c = { a.x1 + RING_SIZE / 2 - CENTER_R, a.y1 + RING_SIZE / 2 - CENTER_R,
                          a.x1 + RING_SIZE / 2 + CENTER_R - 1, a.y1 + RING_SIZE / 2 + CENTER_R - 1 };
    lv_draw_rect(layer, &center, &c);
}

// Redraw one sector (its bounding box), or the center for REG_CENTER.
static void invalidate_sector(int sector)
{
    if (sector < 0 || sector >= SECTORS || !s_disc) {
        return;
    }
    // The wedge's corners and the arc's extremes, in the ring frame.
    int32_t x1 = RING_SIZE, y1 = RING_SIZE, x2 = 0, y2 = 0;
    const float a0 = 60.0f * (float)sector - 30.0f;
    lv_area_t none = { 0, 0, 0, 0 };
    for (int k = 0; k <= 6; k++) {
        lv_point_t p;
        point_on(&p, &none, a0 + 10.0f * (float)k, RING_R);
        x1 = LV_MIN(x1, p.x); x2 = LV_MAX(x2, p.x);
        y1 = LV_MIN(y1, p.y); y2 = LV_MAX(y2, p.y);
    }
    // The apex (the ring's center) is the wedge's other corner.
    x1 = LV_MIN(x1, RING_SIZE / 2); x2 = LV_MAX(x2, RING_SIZE / 2);
    y1 = LV_MIN(y1, RING_SIZE / 2); y2 = LV_MAX(y2, RING_SIZE / 2);
    lv_area_t box = { x1 - 1, y1 - 1, x2 + 1, y2 + 1 };   // in the ring object's coordinates
    lv_obj_invalidate_area(s_disc, &box);
}

// ---- Labels ----

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, int16_t x, int16_t y,
                            int16_t w)
{
    // The frame rectangle's height is the font's line height, rounded up to even
    // so a turned label's pivot is a whole pixel.
    const int16_t h = (int16_t)((font->line_height + 1) & ~1);
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_remove_style_all(label);
    lv_obj_set_clickable(label, false);
    lv_obj_set_scrollable(label, false);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_size(label, w, h);
    // A far label's box is the mirrored rectangle; LVGL's turn then lands the glyphs a
    // pixel up and left of the exact mirror image, hence the nudge.
    lv_obj_set_pos(label, turn_x(x + (s_far ? w : 0)) + (s_far ? FAR_NUDGE : 0),
                   turn_y(y + (s_far ? h : 0)) + (s_far ? FAR_NUDGE : 0));
    if (s_far) {
        lv_obj_set_style_transform_pivot_x(label, LV_PCT(50), 0);
        lv_obj_set_style_transform_pivot_y(label, LV_PCT(50), 0);
        lv_obj_set_style_transform_rotation(label, 1800, 0);
    }
    return label;
}

static size_t plural(char *out, size_t cap, unsigned n, const char *one, const char *many)
{
    return (size_t)snprintf(out, cap, "%u %s", n, n == 1 ? one : many);
}

static void timer_text(char *out, size_t cap, uint32_t now_ms)
{
    if (!counter_settings()->timer_enabled) {
        snprintf(out, cap, "off");
        return;
    }
    const int32_t remaining = slate_timer_remaining_ms(counter_timer(), now_ms);
    char t[SLATE_TIMER_TEXT_MAX];
    slate_timer_format(remaining, t, sizeof(t));
    snprintf(out, cap, remaining < 0 ? "%s over" : "%s left", t);
}

static void value_text(int sector, char *out, size_t cap, uint32_t now_ms)
{
    switch (sector) {
    case 0: plural(out, cap, slate_history_count(counter_history()), "change", "changes"); break;
    case 1: timer_text(out, cap, now_ms); break;
    case 2: plural(out, cap, counter_game()->player_count, "player", "players"); break;
    case 3: {
        const int percent = battery_percent();
        if (percent >= 0) {
            snprintf(out, cap, "battery %d%%", percent);
        } else {
            snprintf(out, cap, "battery --");
        }
        break;
    }
    case 4: snprintf(out, cap, "names \xC2\xB7 icons"); break;   // U+00B7
    default: snprintf(out, cap, "start over"); break;
    }
}

// ---- Events ----

static void activate(int region)
{
    const uint8_t opener = s_opener;
    if (region == REG_CENTER || region == REG_OUTSIDE) {
        ui_ring_close();
    } else if (region == 4) {
        // SPEC section 10, decision 1: Players opens the opener's own player card.
        ui_open_player_card(opener);
    } else if (region >= 0 && region < SECTORS) {
        ui_open_card(SECTOR[region].card, opener);
    }
}

static void set_hot(int region)
{
    if (region == s_hot) {
        return;
    }
    const int before = (s_press >= 0 && s_press < SECTORS && s_hot == s_press) ? s_press : REG_NONE;
    s_hot = region;
    const int after = (s_press >= 0 && s_press < SECTORS && s_hot == s_press) ? s_press : REG_NONE;
    if (before != after) {
        invalidate_sector(before);
        invalidate_sector(after);
    }
}

// Only the finger that pressed on the ring counts. A finger that was already
// down when the ring opened (the one that held the hub) gets no PRESSED, so its
// moves and its release never reach the ring; and the other finger's press is
// not disturbed by it.
static void blocker_event(lv_event_t *e)
{
    lv_point_t p;
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        if (!ui_owner_take(&s_owner)) {
            return;   // the other finger is pressing a sector
        }
    } else if (!ui_owner_is(&s_owner)) {
        return;
    }
    switch (code) {
    case LV_EVENT_PRESSED:
        lv_indev_get_point(lv_indev_active(), &p);
        s_press = region_at(p.x, p.y);
        s_hot = REG_NONE;
        set_hot(s_press);
        break;
    case LV_EVENT_PRESSING:
        lv_indev_get_point(lv_indev_active(), &p);
        set_hot(region_at(p.x, p.y));
        break;
    case LV_EVENT_PRESS_LOST:
        ui_owner_drop(&s_owner);
        set_hot(REG_NONE);
        s_press = REG_NONE;
        break;
    case LV_EVENT_RELEASED: {
        lv_indev_get_point(lv_indev_active(), &p);
        const int region = region_at(p.x, p.y);
        const int pressed = s_press;
        ui_owner_drop(&s_owner);
        set_hot(REG_NONE);
        s_press = REG_NONE;
        if (pressed != REG_NONE && region == pressed) {
            activate(region);
        }
        break;
    }
    default:
        break;
    }
}

// ---- Public ----

void ui_ring_open(lv_obj_t *screen, const slate_layout_t *layout, uint8_t opener)
{
    if (s_blocker || !screen) {
        return;
    }
    s_layout = layout;
    s_opener = opener < layout->player_count ? opener : 0;
    s_far = layout->panel[s_opener].rotation == 180;
    s_origin.x = (layout->width - RING_SIZE) / 2;
    s_origin.y = (layout->height - RING_SIZE) / 2;
    s_press = s_hot = REG_NONE;
    ui_owner_drop(&s_owner);

    ui_counter_set_dim(true);
    ui_hub_set_dim(true);

    s_blocker = ui_plain(screen);
    lv_obj_set_pos(s_blocker, 0, 0);
    lv_obj_set_size(s_blocker, layout->width, layout->height);
    lv_obj_set_clickable(s_blocker, true);
    lv_obj_add_event_cb(s_blocker, blocker_event, LV_EVENT_ALL, NULL);

    s_disc = ui_plain(s_blocker);
    lv_obj_set_pos(s_disc, s_origin.x, s_origin.y);
    lv_obj_set_size(s_disc, RING_SIZE, RING_SIZE);
    lv_obj_add_event_cb(s_disc, disc_draw, LV_EVENT_DRAW_MAIN, NULL);

    // Labels are children of the disc, so their positions are ring-object coordinates.
    const uint32_t now = lv_tick_get();
    for (int i = 0; i < SECTORS; i++) {
        lv_obj_t *name = make_label(s_disc, &slate_font_17, UI_COLOR_BONE, SECTOR[i].x,
                                    (int16_t)(SECTOR[i].y + NAME_DY), LABEL_W);
        lv_label_set_text(name, SECTOR[i].name);
        s_value[i] = make_label(s_disc, &slate_font_13, UI_COLOR_MUTED, SECTOR[i].x,
                                (int16_t)(SECTOR[i].y + VALUE_DY), LABEL_W);
        char text[VALUE_MAX];
        value_text(i, text, sizeof(text), now);
        lv_label_set_text(s_value[i], text);
        if (i == 1) {
            snprintf(s_timer_text, sizeof(s_timer_text), "%s", text);
        }
    }

    // The center: the mark and "Close". The mark is point-symmetric, so a far ring
    // needs no turn, only the mirrored position.
    lv_obj_t *mark = logo_create(s_disc, LOGO_WIDTH_RING);
    lv_obj_update_layout(mark);   // a new object's height reads 0 until laid out
    const int32_t mh = lv_obj_get_height(mark);
    lv_obj_set_pos(mark, turn_x(RING_SIZE / 2 - LOGO_WIDTH_RING / 2 + (s_far ? LOGO_WIDTH_RING : 0)),
                   turn_y(MARK_TOP + (s_far ? mh : 0)));
    lv_obj_t *close = make_label(s_disc, &slate_font_13, UI_COLOR_MUTED, RING_SIZE / 2 - 36, CLOSE_TOP, 72);
    lv_label_set_text(close, "Close");
}

void ui_ring_close(void)
{
    if (!s_blocker) {
        return;
    }
    lv_obj_delete(s_blocker);
    s_blocker = s_disc = NULL;
    memset(s_value, 0, sizeof(s_value));
    s_press = s_hot = REG_NONE;
    ui_owner_drop(&s_owner);
    ui_counter_set_dim(false);
    ui_hub_set_dim(false);
}

bool ui_ring_is_open(void)
{
    return s_blocker != NULL;
}

void ui_ring_tick(uint32_t now_ms)
{
    if (!s_blocker) {
        return;
    }
    char text[VALUE_MAX];
    timer_text(text, sizeof(text), now_ms);
    if (strcmp(text, s_timer_text) != 0) {
        snprintf(s_timer_text, sizeof(s_timer_text), "%s", text);
        lv_label_set_text(s_value[1], text);
    }
}

void ui_ring_destroy(void)
{
    s_blocker = s_disc = NULL;
    memset(s_value, 0, sizeof(s_value));
    s_press = s_hot = REG_NONE;
    ui_owner_drop(&s_owner);
}
