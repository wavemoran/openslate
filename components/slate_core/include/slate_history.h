// History of damage changes since the last new game, newest first.
//
// Quick bursts are combined into one entry: a change to the same player made
// within combine_ms of the previous change adds to the newest entry instead of
// creating a new one. If a combined entry's delta becomes 0 it is removed
// (net no change). When full, the oldest entry is dropped.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "slate_state_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_HISTORY_CAPACITY 200

typedef struct {
    uint8_t player;      // who changed
    int16_t delta;       // net change of this entry (non-zero, -99..99)
    int16_t total;       // the player's damage after the change (0..99)
    uint32_t time_s;     // seconds since the game started, when the entry began
} slate_history_entry_t;

typedef struct {
    slate_history_entry_t entries[SLATE_HISTORY_CAPACITY];  // ring buffer
    uint16_t start;  // index of the oldest entry
    uint16_t count;
    uint32_t combine_ms;
    uint32_t last_change_ms;
    bool can_combine;  // newest entry may still absorb changes
} slate_history_t;

// Empty history; changes within combine_ms of each other are combined.
void slate_history_init(slate_history_t *history, uint32_t combine_ms);
// Remove every entry (new game or reset), keeping combine_ms.
void slate_history_clear(slate_history_t *history);

// Record an applied change (pass the actual delta after clamping, and the new
// total). A zero or out-of-range delta, a total outside 0..99 and an invalid
// player are ignored. now_ms drives combining (wraparound-safe); game_time_s
// is stored in a new entry (a combined change keeps the entry's original time).
void slate_history_record(slate_history_t *history, uint8_t player, int16_t delta, int16_t total,
                          uint32_t now_ms, uint32_t game_time_s);

// Number of entries (0..SLATE_HISTORY_CAPACITY).
uint16_t slate_history_count(const slate_history_t *history);

// index 0 = newest. Returns NULL if index >= count.
const slate_history_entry_t *slate_history_get(const slate_history_t *history, uint16_t index);

// Saved form (versioned, CRC-protected, magic "OSHS"): header (magic, version,
// u16 count), then 9 bytes per entry (player, i16 delta, i16 total, u32
// time_s), oldest first, then CRC32. Returns bytes written, or 0 if cap is
// too small.
#define SLATE_HISTORY_ENCODED_MAX (4 + 1 + 2 + SLATE_HISTORY_CAPACITY * 9 + 4)
size_t slate_history_encode(const slate_history_t *history, uint8_t *buf, size_t cap);
// On success replaces *history (combine state reset: the next change starts a
// new entry). *history is untouched on error.
slate_state_result_t slate_history_decode(const uint8_t *buf, size_t len,
                                          slate_history_t *history, uint32_t combine_ms);

#ifdef __cplusplus
}
#endif
