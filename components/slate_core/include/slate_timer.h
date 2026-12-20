// Game timer: counts down from a set duration, then into overtime.
//
// Time is passed in as milliseconds (uint32_t, wraparound-safe). The board has
// no clock that survives power-off, so a timer restored from flash comes back
// PAUSED (if it was running or paused) with the elapsed time it had when saved.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "slate_state_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SLATE_TIMER_IDLE = 0,     // not started since the last reset
    SLATE_TIMER_RUNNING,
    SLATE_TIMER_PAUSED,
} slate_timer_state_t;

typedef struct {
    uint32_t duration_ms;
    uint32_t elapsed_ms;     // time accrued before the current run
    uint32_t run_started_ms; // valid while RUNNING
    slate_timer_state_t state;
} slate_timer_t;

void slate_timer_init(slate_timer_t *timer, uint32_t duration_ms);

// Change the duration. Elapsed time is kept, so remaining time changes.
void slate_timer_set_duration(slate_timer_t *timer, uint32_t duration_ms);

// IDLE/PAUSED -> RUNNING. No effect if already running.
void slate_timer_start(slate_timer_t *timer, uint32_t now_ms);

// RUNNING -> PAUSED, keeping the elapsed time. No effect otherwise.
void slate_timer_pause(slate_timer_t *timer, uint32_t now_ms);

// Back to IDLE with zero elapsed time (duration kept).
void slate_timer_reset(slate_timer_t *timer);

bool slate_timer_running(const slate_timer_t *timer);
uint32_t slate_timer_elapsed_ms(const slate_timer_t *timer, uint32_t now_ms);

// duration - elapsed. Negative values are overtime.
int32_t slate_timer_remaining_ms(const slate_timer_t *timer, uint32_t now_ms);
bool slate_timer_overtime(const slate_timer_t *timer, uint32_t now_ms);

// Format remaining time for display into buf (NUL-terminated); returns length,
// or 0 if cap is too small (needs at most SLATE_TIMER_TEXT_MAX bytes).
//   counting down: "MM:SS", zero-padded, seconds rounded UP so the display
//                  reads 00:00 exactly when time runs out
//                  (e.g. 3300000 ms -> "55:00", 1 ms -> "00:01", 0 -> "00:00")
//   overtime:      "+MM:SS", seconds rounded DOWN (e.g. -42999 ms -> "+00:42")
// The longest timer is 95 minutes, so minutes are always two digits in
// practice (a longer overtime just grows to three).
#define SLATE_TIMER_TEXT_MAX 12
size_t slate_timer_format(int32_t remaining_ms, char *buf, size_t cap);

// Saved form, version 1 (little-endian, 20 bytes):
//   0 magic "OSTM", 4 version (1), 5 state (slate_timer_state_t as saved),
//   6 reserved (2 bytes, 0), 8 duration_ms (u32), 12 elapsed_ms (u32, as of
//   now_ms), 16 crc32 of bytes 0..15.
#define SLATE_TIMER_STATE_SIZE 20
size_t slate_timer_encode(const slate_timer_t *timer, uint32_t now_ms, uint8_t *buf, size_t cap);
// On success *timer is IDLE (if saved IDLE) or PAUSED with the saved elapsed
// time. *timer is untouched on error.
slate_state_result_t slate_timer_decode(const uint8_t *buf, size_t len, slate_timer_t *timer);

// The line on the Reset card about the timer, which Reset game leaves alone:
// NULL when the timer is off (no line), "Timer keeps running" when it runs
// (overtime included) and "Timer stays paused" when it is paused or not started.
const char *slate_timer_reset_note(bool timer_enabled, bool running);

#ifdef __cplusplus
}
#endif
