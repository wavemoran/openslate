#include "slate_counting.h"

// +1 for the upper/right half, -1 for the other, by position.
static int sign_by_half(slate_count_mode_t mode, int16_t x, int16_t y, int16_t lw, int16_t lh)
{
    if (mode == SLATE_COUNT_BOTTOM_TOP) {
        return y * 2 < lh ? 1 : -1;
    }
    return x * 2 >= lw ? 1 : -1;
}

static int sign_by_dir(slate_count_mode_t mode, slate_dir_t dir)
{
    if (mode == SLATE_COUNT_BOTTOM_TOP) {
        return dir == SLATE_DIR_UP ? 1 : (dir == SLATE_DIR_DOWN ? -1 : 0);
    }
    return dir == SLATE_DIR_RIGHT ? 1 : (dir == SLATE_DIR_LEFT ? -1 : 0);
}

int16_t slate_counting_delta(slate_count_mode_t mode, uint8_t repeat_step,
                             const slate_gesture_event_t *ev, int16_t lw, int16_t lh)
{
    if ((unsigned)mode >= SLATE_COUNT_MODE_COUNT) {
        return 0;
    }
    const int step = repeat_step == SLATE_REPEAT_STEP_FAST ? SLATE_REPEAT_STEP_FAST : 1;
    switch (ev->type) {
    case SLATE_GESTURE_TAP:
        return (int16_t)sign_by_half(mode, ev->x, ev->y, lw, lh);
    case SLATE_GESTURE_LONG_PRESS:
    case SLATE_GESTURE_REPEAT:
        return (int16_t)(sign_by_half(mode, ev->x, ev->y, lw, lh) * step);
    case SLATE_GESTURE_DRAG_STEP:
        return (int16_t)(sign_by_dir(mode, ev->dir) * ev->steps);
    default:
        return 0;
    }
}
