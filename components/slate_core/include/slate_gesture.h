// Touch gesture recognizer: a small state machine fed raw touch samples.
// No allocation, no clock of its own (time is passed in, uint32_t wraparound
// is handled).
//
// Usage: keep one recognizer per player panel and feed it that panel's local
// frame (see slate_layout_to_local), so positions already face the player.
// Call slate_gesture_feed on every touch sample, and also call
// slate_gesture_poll regularly (for example every 20 ms) so that the long
// press and the lost-release timeout fire while the finger is still. Each
// call returns at most one event.
//
// Only two events exist, and both are placed where the finger went DOWN.
// Movement is ignored: a finger that drifts or drags still makes the same
// event, so there is no slop distance.
//   TAP        on release, if the finger was down for less than long_press_ms.
//   LONG_PRESS once, when the finger has been down for long_press_ms (fired
//              by a sample or poll while it is still down, or on release if
//              none came in time). Nothing more follows while it stays down.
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
} slate_gesture_type_t;

typedef struct {
    slate_gesture_type_t type;
    int16_t x, y;        // where the finger went down
} slate_gesture_event_t;

typedef struct {
    uint32_t long_press_ms;
    uint32_t release_timeout_ms;  // no sample for this long: assume released; 0 disables
} slate_gesture_config_t;

#define SLATE_GESTURE_LONG_PRESS_MS_DEFAULT  450
#define SLATE_GESTURE_TIMEOUT_MS_DEFAULT     500

typedef struct {
    slate_gesture_config_t cfg;
    bool down;
    bool held;           // long press fired
    int16_t x0, y0;      // press point
    uint32_t t0;         // press time
    uint32_t last_sample_ms;
} slate_gesture_t;

void slate_gesture_config_defaults(slate_gesture_config_t *cfg);
void slate_gesture_init(slate_gesture_t *g, const slate_gesture_config_t *cfg);

// Feed one touch sample. pressed=false means the finger is up (feeding it
// while already up is harmless).
slate_gesture_event_t slate_gesture_feed(slate_gesture_t *g, bool pressed, int16_t x, int16_t y,
                                         uint32_t now_ms);

// Advance time without a new sample: fires LONG_PRESS and applies the
// release timeout.
slate_gesture_event_t slate_gesture_poll(slate_gesture_t *g, uint32_t now_ms);

// Forget any gesture in progress (for example when the screen turns off).
void slate_gesture_reset(slate_gesture_t *g);

#ifdef __cplusplus
}
#endif
