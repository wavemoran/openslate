#include "slate_auto_off.h"

void slate_auto_off_init(slate_auto_off_t *a, uint32_t now_ms)
{
    a->last_ms = now_ms;
    a->minutes = 0;
}

void slate_auto_off_note_activity(slate_auto_off_t *a, uint32_t at_ms)
{
    if ((int32_t)(at_ms - a->last_ms) > 0) {
        a->last_ms = at_ms;
    }
}

bool slate_auto_off_check(slate_auto_off_t *a, bool enabled, uint8_t minutes, bool inhibited, uint32_t now_ms)
{
    if (minutes != a->minutes) {
        a->minutes = minutes;
        a->last_ms = now_ms;   // a new setting starts the idle time again
    }
    if (!enabled || minutes == 0 || inhibited) {
        a->last_ms = now_ms;
        return false;
    }
    const uint32_t idle_ms = now_ms - a->last_ms;
    if ((int32_t)idle_ms < 0) {
        return false;   // the activity is newer than `now`
    }
    return idle_ms >= (uint32_t)minutes * SLATE_AUTO_OFF_MS_PER_MINUTE;
}
