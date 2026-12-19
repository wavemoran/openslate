// Auto-off: tells when the board has been left alone long enough to switch
// itself off. No allocation, no clock of its own (time is passed in, uint32_t
// wraparound is handled).
//
// Call slate_auto_off_note_activity for every touch or key press, and
// slate_auto_off_check about once a second with the saved setting. Idle time
// counts from the latest activity.
//   - While the setting is off, or `inhibited` is true (a running game
//     timer), the check counts as activity, so the full idle time starts again
//     when that ends.
//   - Turning the setting on, or changing the minutes, also starts the idle
//     time again: old idle time never causes an immediate switch-off.
//   - An activity time slightly newer than `now` (another task wrote it after
//     `now` was read) counts as no idle time at all.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t last_ms;    // time of the latest activity
    uint8_t minutes;     // the minutes the last check saw
} slate_auto_off_t;

#define SLATE_AUTO_OFF_MS_PER_MINUTE 60000u

void slate_auto_off_init(slate_auto_off_t *a, uint32_t now_ms);

// Something happened at `at_ms`. An older time than the latest one is ignored.
void slate_auto_off_note_activity(slate_auto_off_t *a, uint32_t at_ms);

// True when the board should switch off now: enabled, minutes above 0, not
// inhibited, and idle for at least `minutes`. It stays true until activity is
// noted.
bool slate_auto_off_check(slate_auto_off_t *a, bool enabled, uint8_t minutes, bool inhibited, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
