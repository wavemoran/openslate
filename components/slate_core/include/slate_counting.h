// Maps a gesture event (in the player's own frame) to a life delta.
#pragma once

#include <stdint.h>

#include "slate_gesture.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SLATE_COUNT_UP_DOWN = 0,    // upper half / drag up = +1, lower half / drag down = -1
    SLATE_COUNT_LEFT_RIGHT,     // right half / drag right = +1, left half / drag left = -1
    SLATE_COUNT_MODE_COUNT,
} slate_count_mode_t;

#define SLATE_REPEAT_STEP_DEFAULT 1
#define SLATE_REPEAT_STEP_FAST    5

// Life delta for `ev`. lw and lh are the size of the player's frame (from
// slate_layout_to_local), used to find the half a tap or hold landed in.
//   TAP         +1 / -1 by half
//   LONG_PRESS, REPEAT  +/-repeat_step by the half the finger is in (the long
//               press counts as the first repeat). repeat_step is 1 or 5;
//               anything else is treated as 1.
//   DRAG_STEP   +/-1 per step along the counting axis; the other axis is 0
//   SWIPE, NONE 0 (the drag steps already counted a swipe)
// An invalid mode gives 0.
int16_t slate_counting_delta(slate_count_mode_t mode, uint8_t repeat_step,
                             const slate_gesture_event_t *ev, int16_t lw, int16_t lh);

#ifdef __cplusplus
}
#endif
