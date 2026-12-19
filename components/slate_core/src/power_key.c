#include "slate_power_key.h"

#include <string.h>

void slate_power_key_config_defaults(slate_power_key_config_t *cfg)
{
    cfg->show_ms = SLATE_POWER_KEY_SHOW_MS_DEFAULT;
    cfg->off_ms = SLATE_POWER_KEY_OFF_MS_DEFAULT;
}

void slate_power_key_init(slate_power_key_t *k, const slate_power_key_config_t *cfg)
{
    memset(k, 0, sizeof(*k));
    k->cfg = *cfg;
    if (k->cfg.off_ms <= k->cfg.show_ms) {
        k->cfg.off_ms = k->cfg.show_ms + 1;   // keeps the progress range above zero
    }
}

static slate_power_key_event_t make(slate_power_key_type_t type, float progress)
{
    slate_power_key_event_t ev = { .type = type, .progress = progress };
    return ev;
}

slate_power_key_event_t slate_power_key_feed(slate_power_key_t *k, bool pressed, uint32_t now_ms)
{
    if (!k->started) {
        k->started = true;
        k->level = pressed;
        k->state = pressed ? SLATE_POWER_KEY_STATE_IGNORED : SLATE_POWER_KEY_STATE_IDLE;
        return make(SLATE_POWER_KEY_NONE, 0);
    }

    // Debounce: a change counts on its second sample in a row.
    bool confirmed = false;
    uint32_t change_ms = 0;
    if (pressed == k->level) {
        k->pending = false;
    } else if (!k->pending) {
        k->pending = true;
        k->pending_ms = now_ms;
    } else {
        k->level = pressed;
        k->pending = false;
        confirmed = true;
        change_ms = k->pending_ms;
    }

    if (k->state == SLATE_POWER_KEY_STATE_IGNORED) {
        if (confirmed) {
            k->state = SLATE_POWER_KEY_STATE_IDLE;
        }
        return make(SLATE_POWER_KEY_NONE, 0);
    }
    if (k->state == SLATE_POWER_KEY_STATE_IDLE) {
        if (!confirmed) {
            return make(SLATE_POWER_KEY_NONE, 0);
        }
        k->state = SLATE_POWER_KEY_STATE_DOWN;   // a confirmed change from up is a press
        k->t0 = change_ms;
        confirmed = false;   // the press itself is not a release
    }
    if (k->state == SLATE_POWER_KEY_STATE_DONE) {
        if (!k->level) {
            k->state = SLATE_POWER_KEY_STATE_IDLE;
            return make(SLATE_POWER_KEY_RELEASED_AFTER_DONE, 0);
        }
        return make(SLATE_POWER_KEY_NONE, 0);
    }

    // DOWN. A confirmed change here is a release, judged by its first sample.
    if (confirmed) {
        const uint32_t held = change_ms - k->t0;
        if (held < k->cfg.show_ms) {
            k->state = SLATE_POWER_KEY_STATE_IDLE;
            return make(SLATE_POWER_KEY_SHORT_PRESS, 0);
        }
        if (held < k->cfg.off_ms) {
            k->state = SLATE_POWER_KEY_STATE_IDLE;
            return make(SLATE_POWER_KEY_CANCEL, 0);
        }
        k->state = SLATE_POWER_KEY_STATE_DONE;   // it was held the whole time
        return make(SLATE_POWER_KEY_HOLD_DONE, 0);
    }
    if (k->pending) {
        return make(SLATE_POWER_KEY_NONE, 0);   // a release is unconfirmed: say nothing yet
    }
    const uint32_t elapsed = now_ms - k->t0;
    if (elapsed >= k->cfg.off_ms) {
        k->state = SLATE_POWER_KEY_STATE_DONE;
        return make(SLATE_POWER_KEY_HOLD_DONE, 0);
    }
    if (elapsed >= k->cfg.show_ms) {
        return make(SLATE_POWER_KEY_HOLD,
                    (float)(elapsed - k->cfg.show_ms) / (float)(k->cfg.off_ms - k->cfg.show_ms));
    }
    return make(SLATE_POWER_KEY_NONE, 0);
}

uint32_t slate_power_key_poll_ms(const slate_power_key_t *k, bool last_pressed, bool finger_down)
{
    const bool idle = k->started && !last_pressed && !k->pending && k->state == SLATE_POWER_KEY_STATE_IDLE;
    if (!idle) {
        return SLATE_POWER_KEY_POLL_FAST_MS;
    }
    return finger_down ? SLATE_POWER_KEY_POLL_TOUCH_MS : SLATE_POWER_KEY_POLL_IDLE_MS;
}
