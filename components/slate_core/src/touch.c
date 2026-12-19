#include "slate_touch.h"

#include <string.h>

#define EVENT_LIFT     1
#define EVENT_CONTACT  2

#define POINT_BYTES    6    // one point in a read
#define SECOND_POINT   8    // offset of the second point in a read (2 header bytes + 6)
#define READ_BYTES     14

typedef struct {
    int event;
    int id;
    int x, y;
} point_t;

// Decode the 4 bytes: event and x high nibble, x low, id and y high nibble, y low.
static point_t decode(const uint8_t *f)
{
    point_t r;
    r.event = f[0] >> 6;
    r.x = ((f[0] & 0x0f) << 8) | f[1];
    r.id = f[2] >> 4;
    r.y = ((f[2] & 0x0f) << 8) | f[3];
    return r;
}

static bool id_ok(const point_t *p)
{
    return p->id < SLATE_TOUCH_FINGERS;
}

static bool in_range(const slate_touch_t *t, const point_t *p)
{
    return p->x < t->width && p->y < t->height;
}

static int abs_diff(int a, int b)
{
    return a > b ? a - b : b - a;
}

// A frame with its first bytes missing, accepted for finger i only if it is credible.
static bool shifted_ok(const slate_touch_t *t, int i, const uint8_t *frame, int event)
{
    const point_t p = decode(frame);
    const slate_touch_finger_t *f = &t->finger[i];
    return p.event == event && p.id == i && in_range(t, &p) &&
           abs_diff(p.x, f->x) <= SLATE_TOUCH_SHIFT_MAX_PX &&
           abs_diff(p.y, f->y) <= SLATE_TOUCH_SHIFT_MAX_PX;
}

// 1 or 2 bytes missing: the frame's first point starts at offset 1 (buf[0] is
// the count) or 0, the second point 6 bytes later. Returns the event (contact
// or lift) listed for finger i, or 0.
static int try_shifted(const slate_touch_t *t, int i, const uint8_t *buf, size_t len)
{
    static const size_t offsets[2] = { 1, 0 };
    if (len < 4) {
        return 0;   // too short for any point
    }
    for (int event = EVENT_CONTACT; event >= EVENT_LIFT; event--) {
        for (size_t o = 0; o < 2; o++) {
            if (offsets[o] == 1 && (buf[0] < 1 || buf[0] > 2)) {
                continue;   // one byte missing needs the count there
            }
            for (size_t k = 0; k < 2; k++) {
                const size_t start = offsets[o] + k * POINT_BYTES;
                if (len >= start + 4 && shifted_ok(t, i, buf + start, event)) {
                    return event;
                }
            }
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

// A listed point: a lift releases the finger, anything else presses it.
static void apply_point(slate_touch_t *t, const point_t *p, bool *listed)
{
    slate_touch_finger_t *f = &t->finger[p->id];
    listed[p->id] = true;
    f->garbled = 0;
    f->missing = 0;
    if (p->event == EVENT_LIFT) {
        f->held = false;
    } else {
        if (!f->after_garbled) {   // the first point after a garbled read can be off by 15 px or more
            f->x = (int16_t)p->x;
            f->y = (int16_t)p->y;
        }
        f->held = true;
    }
    f->after_garbled = false;
}

// A second point is believed only if it cannot be a restarted frame: its own
// id, in range, and not the first point again.
static bool second_ok(const slate_touch_t *t, const point_t *first, const point_t *second)
{
    return id_ok(second) && second->id != first->id && in_range(t, second) &&
           !(second->x == first->x && second->y == first->y);
}

// Read a clean frame: apply its points. Returns false if the first point is bad.
static bool read_clean(slate_touch_t *t, const uint8_t *buf, size_t len, bool *listed)
{
    if (len < POINT_BYTES || buf[0] == 0xff || buf[1] < 1 || buf[1] > 2) {
        return false;
    }
    const point_t first = decode(buf + 2);
    if (!id_ok(&first) || (first.event != EVENT_LIFT && !in_range(t, &first))) {
        return false;
    }
    apply_point(t, &first, listed);
    if (buf[1] == 2 && len >= READ_BYTES) {
        const point_t second = decode(buf + SECOND_POINT);
        if (second_ok(t, &first, &second)) {
            apply_point(t, &second, listed);
        }
    }
    return true;
}

slate_touch_result_t slate_touch_feed(slate_touch_t *t, const uint8_t *buf, size_t len, bool read_ok)
{
    bool listed[SLATE_TOUCH_FINGERS] = { false };
    const bool clean = read_ok && read_clean(t, buf, len, listed);

    for (int i = 0; i < SLATE_TOUCH_FINGERS; i++) {
        slate_touch_finger_t *f = &t->finger[i];
        if (!f->held || listed[i]) {
            continue;
        }
        if (clean) {
            // Not in this read: keep it, and let a second read in a row decide.
            f->garbled = 0;
            f->missing++;
            f->after_garbled = f->missing < SLATE_TOUCH_MISSING_READS;
            f->held = f->after_garbled;
            continue;
        }
        f->missing = 0;
        const int event = read_ok ? try_shifted(t, i, buf, len) : 0;
        if (event == EVENT_LIFT) {
            f->held = false;
            f->after_garbled = false;
            continue;
        }
        // A garbled read, not a lift: keep the finger where it was.
        f->garbled = event == EVENT_CONTACT ? 0 : (uint8_t)(f->garbled + 1);
        f->held = f->garbled < SLATE_TOUCH_RELEASE_READS;
        f->after_garbled = f->held;
    }

    slate_touch_result_t r;
    for (int i = 0; i < SLATE_TOUCH_FINGERS; i++) {
        r.finger[i].pressed = t->finger[i].held;
        r.finger[i].x = t->finger[i].x;
        r.finger[i].y = t->finger[i].y;
    }
    return r;
}

bool slate_touch_any_pressed(const slate_touch_result_t *r)
{
    for (int i = 0; i < SLATE_TOUCH_FINGERS; i++) {
        if (r->finger[i].pressed) {
            return true;
        }
    }
    return false;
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
