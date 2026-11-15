#include "slate_gesture.h"

#include <stdlib.h>
#include <string.h>

static const slate_gesture_event_t NO_EVENT = { 0 };

void slate_gesture_config_defaults(slate_gesture_config_t *cfg)
{
    cfg->slop_px = SLATE_GESTURE_SLOP_PX_DEFAULT;
    cfg->long_press_ms = SLATE_GESTURE_LONG_PRESS_MS_DEFAULT;
    cfg->repeat_ms = SLATE_GESTURE_REPEAT_MS_DEFAULT;
    cfg->step_px = SLATE_GESTURE_STEP_PX_DEFAULT;
    cfg->release_timeout_ms = SLATE_GESTURE_TIMEOUT_MS_DEFAULT;
}

void slate_gesture_init(slate_gesture_t *g, const slate_gesture_config_t *cfg)
{
    memset(g, 0, sizeof(*g));
    g->cfg = *cfg;
    if (g->cfg.step_px == 0) {
        g->cfg.step_px = 1;
    }
}

void slate_gesture_reset(slate_gesture_t *g)
{
    const slate_gesture_config_t cfg = g->cfg;
    slate_gesture_init(g, &cfg);
}

static slate_gesture_event_t make(slate_gesture_type_t type, const slate_gesture_t *g)
{
    slate_gesture_event_t ev = { .type = type, .x = g->x, .y = g->y };
    return ev;
}

static slate_dir_t dir_of(bool vertical, int delta)
{
    if (vertical) {
        return delta < 0 ? SLATE_DIR_UP : SLATE_DIR_DOWN;
    }
    return delta < 0 ? SLATE_DIR_LEFT : SLATE_DIR_RIGHT;
}

static bool outside_slop(const slate_gesture_t *g)
{
    const int32_t dx = g->x - g->x0;
    const int32_t dy = g->y - g->y0;
    const int32_t slop = g->cfg.slop_px;
    return dx * dx + dy * dy > slop * slop;
}

// Events that depend on the current position and time while the finger is down.
static slate_gesture_event_t advance(slate_gesture_t *g, uint32_t now_ms)
{
    if (g->held) {
        if (now_ms - g->last_repeat_ms >= g->cfg.repeat_ms) {
            g->last_repeat_ms = now_ms;
            return make(SLATE_GESTURE_REPEAT, g);
        }
        return NO_EVENT;
    }
    if (!g->dragging && outside_slop(g)) {
        g->dragging = true;
        g->vertical = abs(g->y - g->y0) >= abs(g->x - g->x0);
        g->anchor = g->vertical ? g->y0 : g->x0;
    }
    if (g->dragging) {
        const int16_t pos = g->vertical ? g->y : g->x;
        const int travel = pos - g->anchor;
        int steps = abs(travel) / g->cfg.step_px;
        if (steps > 255) {
            steps = 255;   // the rest is reported by the next call
        }
        if (steps == 0) {
            return NO_EVENT;
        }
        const int signed_dist = travel < 0 ? -steps * g->cfg.step_px : steps * g->cfg.step_px;
        g->anchor = (int16_t)(g->anchor + signed_dist);
        slate_gesture_event_t ev = make(SLATE_GESTURE_DRAG_STEP, g);
        ev.dir = dir_of(g->vertical, travel);
        ev.steps = (uint8_t)steps;
        return ev;
    }
    if (now_ms - g->t0 >= g->cfg.long_press_ms) {
        g->held = true;
        g->last_repeat_ms = now_ms;
        return make(SLATE_GESTURE_LONG_PRESS, g);
    }
    return NO_EVENT;
}

// The finger came up at end_ms: decide between tap, swipe and nothing.
static slate_gesture_event_t release(slate_gesture_t *g, uint32_t end_ms)
{
    slate_gesture_event_t ev = NO_EVENT;
    if (g->dragging) {
        const int dx = g->x - g->x0;
        const int dy = g->y - g->y0;
        ev = make(SLATE_GESTURE_SWIPE, g);
        ev.dir = dir_of(g->vertical, g->vertical ? dy : dx);
        ev.distance = (int16_t)abs(g->vertical ? dy : dx);
    } else if (!g->held && end_ms - g->t0 < g->cfg.long_press_ms) {
        ev = make(SLATE_GESTURE_TAP, g);
        ev.x = g->x0;
        ev.y = g->y0;
    }
    g->down = false;
    g->dragging = false;
    g->held = false;
    return ev;
}

static bool timed_out(const slate_gesture_t *g, uint32_t now_ms)
{
    return g->cfg.release_timeout_ms != 0 &&
           now_ms - g->last_sample_ms > g->cfg.release_timeout_ms;
}

slate_gesture_event_t slate_gesture_poll(slate_gesture_t *g, uint32_t now_ms)
{
    if (!g->down) {
        return NO_EVENT;
    }
    if (timed_out(g, now_ms)) {
        return release(g, g->last_sample_ms);
    }
    return advance(g, now_ms);
}

slate_gesture_event_t slate_gesture_feed(slate_gesture_t *g, bool pressed, int16_t x, int16_t y,
                                         uint32_t now_ms)
{
    slate_gesture_event_t pending = NO_EVENT;
    if (g->down && timed_out(g, now_ms)) {
        // The release was lost. Finish the old gesture; a new press below
        // starts a fresh one.
        pending = release(g, g->last_sample_ms);
    }
    if (!pressed) {
        // The coordinates of a release sample are not trusted: the last
        // pressed point is used.
        return g->down ? release(g, now_ms) : pending;
    }
    if (!g->down) {
        g->down = true;
        g->dragging = false;
        g->held = false;
        g->x0 = x;
        g->y0 = y;
        g->t0 = now_ms;
        g->x = x;
        g->y = y;
        g->last_sample_ms = now_ms;
        return pending;
    }
    g->x = x;
    g->y = y;
    g->last_sample_ms = now_ms;
    return advance(g, now_ms);
}
