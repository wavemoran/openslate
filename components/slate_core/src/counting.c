#include "slate_counting.h"

// +1 for the upper/right half, -1 for the other, by position.
static int sign_by_half(slate_count_mode_t mode, int16_t x, int16_t y, int16_t lw, int16_t lh)
{
    if (mode == SLATE_COUNT_BOTTOM_TOP) {
        return y * 2 < lh ? 1 : -1;
    }
    return x * 2 >= lw ? 1 : -1;
}

int16_t slate_counting_delta(slate_count_mode_t mode, const slate_gesture_event_t *ev,
                             int16_t lw, int16_t lh)
{
    if ((unsigned)mode >= SLATE_COUNT_MODE_COUNT) {
        return 0;
    }
    switch (ev->type) {
    case SLATE_GESTURE_TAP:
        return (int16_t)sign_by_half(mode, ev->x, ev->y, lw, lh);
    case SLATE_GESTURE_LONG_PRESS:
        return (int16_t)(sign_by_half(mode, ev->x, ev->y, lw, lh) * SLATE_HOLD_STEP);
    default:
        return 0;
    }
}
