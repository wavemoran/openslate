#include "slate_gesture.h"

#include <string.h>

static const slate_gesture_event_t NO_EVENT = { 0 };

void slate_gesture_config_defaults(slate_gesture_config_t *cfg)
{
    cfg->long_press_ms = SLATE_GESTURE_LONG_PRESS_MS_DEFAULT;
    cfg->release_timeout_ms = SLATE_GESTURE_TIMEOUT_MS_DEFAULT;
}

void slate_gesture_init(slate_gesture_t *g, const slate_gesture_config_t *cfg)
{
    memset(g, 0, sizeof(*g));
    g->cfg = *cfg;
}

void slate_gesture_reset(slate_gesture_t *g)
{
    const slate_gesture_config_t cfg = g->cfg;
    slate_gesture_init(g, &cfg);
}

static slate_gesture_event_t make(slate_gesture_type_t type, const slate_gesture_t *g)
{
    slate_gesture_event_t ev = { .type = type, .x = g->x0, .y = g->y0 };
    return ev;
}

// The long press, once, when the finger has been down long enough.
static slate_gesture_event_t advance(slate_gesture_t *g, uint32_t now_ms)
{
    if (!g->held && now_ms - g->t0 >= g->cfg.long_press_ms) {
        g->held = true;
        return make(SLATE_GESTURE_LONG_PRESS, g);
    }
    return NO_EVENT;
}

// The finger came up at end_ms: a short press is a tap, a long one that has not
// fired yet fires now, and a held one has nothing left to say.
static slate_gesture_event_t release(slate_gesture_t *g, uint32_t end_ms)
{
    slate_gesture_event_t ev = NO_EVENT;
    if (!g->held) {
        ev = make(end_ms - g->t0 < g->cfg.long_press_ms ? SLATE_GESTURE_TAP : SLATE_GESTURE_LONG_PRESS, g);
    }
    g->down = false;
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
        return g->down ? release(g, now_ms) : pending;
    }
    if (!g->down) {
        g->down = true;
        g->held = false;
        g->x0 = x;
        g->y0 = y;
        g->t0 = now_ms;
        g->last_sample_ms = now_ms;
        return pending;
    }
    g->last_sample_ms = now_ms;
    return advance(g, now_ms);
}
