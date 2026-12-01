// Maps a gesture event (in the player's own frame) to a damage delta.
#pragma once

#include <stdint.h>

#include "slate_gesture.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SLATE_COUNT_LEFT_RIGHT = 0, // right half = +1, left half = -1 (default)
    SLATE_COUNT_BOTTOM_TOP,     // top half = +1, bottom half = -1
    SLATE_COUNT_MODE_COUNT,
} slate_count_mode_t;

// What one press-and-hold counts.
#define SLATE_HOLD_STEP 5

// Damage delta for `ev`. lw and lh are the size of the player's frame (from
// slate_layout_to_local), used to find the half the finger went down in.
//   TAP         +1 / -1 by half
//   LONG_PRESS  +SLATE_HOLD_STEP / -SLATE_HOLD_STEP by half, once per hold
//   NONE        0
// Dragging and swiping do not count. An invalid mode gives 0.
int16_t slate_counting_delta(slate_count_mode_t mode, const slate_gesture_event_t *ev,
                             int16_t lw, int16_t lh);

#ifdef __cplusplus
}
#endif
