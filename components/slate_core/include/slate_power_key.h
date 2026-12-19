// Power key state machine: turns samples of the key level into short press,
// hold and power-off events. No allocation, no clock of its own (time is
// passed in, uint32_t wraparound is handled).
//
// Usage: call slate_power_key_feed on a steady poll (for example every 20 ms)
// with the key level. Each call returns at most one event.
//
// The level is debounced: a change counts after two equal samples in a row,
// and the press or release is timed from the FIRST sample of the change, so a
// late confirmation does not change the verdict.
//   SHORT_PRESS         released before show_ms (the "back" key).
//   HOLD                on every feed once the key has been held show_ms;
//                       progress runs 0..1 from show_ms to off_ms.
//   CANCEL              released after show_ms but before off_ms.
//   HOLD_DONE           once, when the key has been held off_ms. It cannot be
//                       cancelled after this.
//   RELEASED_AFTER_DONE once, when the key is up again after HOLD_DONE: now it
//                       is safe to cut power.
// While a release is unconfirmed (one sample) no event is emitted, so a
// release before off_ms never becomes HOLD_DONE. A key already down at the
// first feed (the press that switched the board on) is ignored until released.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SLATE_POWER_KEY_NONE = 0,
    SLATE_POWER_KEY_SHORT_PRESS,
    SLATE_POWER_KEY_HOLD,
    SLATE_POWER_KEY_CANCEL,
    SLATE_POWER_KEY_HOLD_DONE,
    SLATE_POWER_KEY_RELEASED_AFTER_DONE,
} slate_power_key_type_t;

typedef struct {
    slate_power_key_type_t type;
    float progress;      // HOLD only: 0 (at show_ms) up to just under 1 (off_ms)
} slate_power_key_event_t;

typedef struct {
    uint32_t show_ms;    // held this long: the power-off screen appears
    uint32_t off_ms;     // held this long: power off (must be above show_ms)
} slate_power_key_config_t;

#define SLATE_POWER_KEY_SHOW_MS_DEFAULT  500
#define SLATE_POWER_KEY_OFF_MS_DEFAULT   2000

typedef enum {
    SLATE_POWER_KEY_STATE_IDLE = 0,
    SLATE_POWER_KEY_STATE_IGNORED,   // down at the first feed, waiting for release
    SLATE_POWER_KEY_STATE_DOWN,
    SLATE_POWER_KEY_STATE_DONE,      // HOLD_DONE sent
} slate_power_key_state_t;

typedef struct {
    slate_power_key_config_t cfg;
    slate_power_key_state_t state;
    bool started;        // the first sample has been seen
    bool level;          // debounced level
    bool pending;        // one sample differs from the debounced level
    uint32_t pending_ms; // time of that first sample
    uint32_t t0;         // time the press began
} slate_power_key_t;

void slate_power_key_config_defaults(slate_power_key_config_t *cfg);
void slate_power_key_init(slate_power_key_t *k, const slate_power_key_config_t *cfg);

// Feed one sample of the key level (true = pressed).
slate_power_key_event_t slate_power_key_feed(slate_power_key_t *k, bool pressed, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
