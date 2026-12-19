#include "slate_touch.h"

#include <string.h>

#define EVENT_LIFT     1
#define EVENT_CONTACT  2

typedef struct {
    int event;
    int x, y;
} frame_t;

// Decode the 4 bytes: event and x high nibble, x low, y high nibble, y low.
static frame_t decode(const uint8_t *f)
{
    frame_t r;
    r.event = f[0] >> 6;
    r.x = ((f[0] & 0x0f) << 8) | f[1];
    r.y = ((f[2] & 0x0f) << 8) | f[3];
    return r;
}

static bool in_range(const slate_touch_t *t, const frame_t *f)
{
    return f->x < t->width && f->y < t->height;
}

static int abs_diff(int a, int b)
{
    return a > b ? a - b : b - a;
}

// A frame with its first bytes missing, accepted only if it is credible.
static bool shifted_ok(const slate_touch_t *t, const uint8_t *frame, int event)
{
    const frame_t f = decode(frame);
    return f.event == event && in_range(t, &f) &&
           abs_diff(f.x, t->x) <= SLATE_TOUCH_SHIFT_MAX_PX &&
           abs_diff(f.y, t->y) <= SLATE_TOUCH_SHIFT_MAX_PX;
}

// 1 or 2 bytes missing. Returns the event (contact or lift) or 0.
static int try_shifted(const slate_touch_t *t, const uint8_t *buf, size_t len)
{
    for (int event = EVENT_CONTACT; event >= EVENT_LIFT; event--) {
        // One byte missing: buf[0] is the count, the frame starts at buf[1].
        if (len >= 5 && buf[0] >= 1 && buf[0] <= 2 && shifted_ok(t, buf + 1, event)) {
            return event;
        }
        // Two bytes missing: the frame starts at buf[0].
        if (len >= 4 && shifted_ok(t, buf, event)) {
            return event;
        }
    }
    return 0;
}

void slate_touch_init(slate_touch_t *t, int16_t width, int16_t height)
{
    memset(t, 0, sizeof(*t));
    t->width = width;
    t->height = height;
}

slate_touch_state_t slate_touch_feed(slate_touch_t *t, const uint8_t *buf, size_t len, bool read_ok)
{
    bool contact = false;
    bool lift = false;
    bool garbled_contact = false;   // a shifted contact

    if (read_ok && len >= 6 && buf[0] != 0xff && buf[1] >= 1 && buf[1] <= 2) {
        const frame_t f = decode(buf + 2);
        if (f.event == EVENT_LIFT) {
            lift = true;
        } else if (in_range(t, &f)) {
            contact = true;
            if (!t->after_garbled) {   // the first point after a garbled read can be off by 15 px or more
                t->x = (int16_t)f.x;
                t->y = (int16_t)f.y;
            }
        }
    }
    if (!contact && !lift && t->held && read_ok) {
        const int event = try_shifted(t, buf, len);
        lift = event == EVENT_LIFT;
        garbled_contact = event == EVENT_CONTACT;
    }

    if (contact) {
        t->held = true;
        t->garbled = 0;
        t->after_garbled = false;
    } else if (lift) {
        t->held = false;
        t->after_garbled = false;
    } else if (t->held) {
        // A garbled read, not a lift: keep the finger where it was.
        t->garbled = garbled_contact ? 0 : (uint8_t)(t->garbled + 1);
        if (t->garbled >= SLATE_TOUCH_RELEASE_READS) {
            t->held = false;
            t->after_garbled = false;
        } else {
            t->after_garbled = true;
        }
    }
    slate_touch_state_t s = { .pressed = t->held, .x = t->x, .y = t->y };
    return s;
}

void slate_touch_poll_init(slate_touch_poll_t *p, uint32_t now_ms)
{
    p->last_ms = now_ms;
}

uint32_t slate_touch_poll_next(slate_touch_poll_t *p, bool pressed, uint32_t now_ms)
{
    if (pressed) {
        p->last_ms = now_ms;
        return SLATE_TOUCH_POLL_FAST_MS;
    }
    return (now_ms - p->last_ms) < SLATE_TOUCH_POLL_LINGER_MS ? SLATE_TOUCH_POLL_FAST_MS
                                                              : SLATE_TOUCH_POLL_SLOW_MS;
}
