// Touch gesture recognizer: a small state machine fed raw touch samples.
// No allocation, no clock of its own (time is passed in, uint32_t wraparound
// is handled).
//
// Usage: keep one recognizer per player panel and feed it that panel's local
// frame (see slate_layout_to_local), so directions and positions already
// face the player. Call slate_gesture_feed on every touch sample, and also
// call slate_gesture_poll regularly (for example every 20 ms) so that long
// presses, repeats and the lost-release timeout fire while the finger is
// still. Each call returns at most one event.
//
// Events:
//   TAP        on release, if the finger never moved beyond the slop distance
//              and was down for less than long_press_ms. x,y: where it went down.
//   LONG_PRESS once, when a still finger has been down for long_press_ms.
//   REPEAT     every repeat_ms after that while the finger is still down.
//   DRAG_STEP  once the finger has moved beyond the slop distance: one step
//              for every step_px of travel along the dominant axis, in the
//              direction of travel (steps = how many steps this call covers).
//              Reversing direction steps back across the same anchor points.
//   SWIPE      on release after a drag: dir and distance (px along the
//              dominant axis, start to end).
// A finger that is still down after a long press is "held": further movement
// is ignored and its release produces no event.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SLATE_GESTURE_NONE = 0,
    SLATE_GESTURE_TAP,
    SLATE_GESTURE_LONG_PRESS,
    SLATE_GESTURE_REPEAT,
    SLATE_GESTURE_SWIPE,
    SLATE_GESTURE_DRAG_STEP,
} slate_gesture_type_t;

typedef enum {
    SLATE_DIR_NONE = 0,
    SLATE_DIR_UP,
    SLATE_DIR_DOWN,
    SLATE_DIR_LEFT,
    SLATE_DIR_RIGHT,
} slate_dir_t;

typedef struct {
    slate_gesture_type_t type;
    slate_dir_t dir;     // SWIPE, DRAG_STEP
    int16_t x, y;        // TAP: press point; others: current (or release) point
    int16_t distance;    // SWIPE: pixels along the dominant axis
    uint8_t steps;       // DRAG_STEP: number of steps (at least 1)
} slate_gesture_event_t;

typedef struct {
    uint16_t slop_px;           // movement up to this far still counts as a tap/hold
    uint32_t long_press_ms;
    uint32_t repeat_ms;
    uint16_t step_px;
    uint32_t release_timeout_ms;  // no sample for this long: assume released; 0 disables
} slate_gesture_config_t;

#define SLATE_GESTURE_SLOP_PX_DEFAULT        10
#define SLATE_GESTURE_LONG_PRESS_MS_DEFAULT  450
#define SLATE_GESTURE_REPEAT_MS_DEFAULT      150
#define SLATE_GESTURE_STEP_PX_DEFAULT        24
#define SLATE_GESTURE_TIMEOUT_MS_DEFAULT     500

typedef struct {
    slate_gesture_config_t cfg;
    bool down;
    bool dragging;       // moved beyond the slop distance
    bool held;           // long press fired
    bool vertical;       // drag axis (valid while dragging)
    int16_t x0, y0;      // press point
    int16_t x, y;        // latest point
    int16_t anchor;      // drag position (along the axis) of the last step
    uint32_t t0;         // press time
    uint32_t last_sample_ms;
    uint32_t last_repeat_ms;
} slate_gesture_t;

void slate_gesture_config_defaults(slate_gesture_config_t *cfg);
void slate_gesture_init(slate_gesture_t *g, const slate_gesture_config_t *cfg);

// Feed one touch sample. pressed=false means the finger is up (feeding it
// while already up is harmless).
slate_gesture_event_t slate_gesture_feed(slate_gesture_t *g, bool pressed, int16_t x, int16_t y,
                                         uint32_t now_ms);

// Advance time without a new sample: fires LONG_PRESS and REPEAT, and applies
// the release timeout.
slate_gesture_event_t slate_gesture_poll(slate_gesture_t *g, uint32_t now_ms);

// Forget any gesture in progress (for example when the screen turns off).
void slate_gesture_reset(slate_gesture_t *g);

#ifdef __cplusplus
}
#endif
