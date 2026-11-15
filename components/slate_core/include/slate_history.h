// History of changes since the last new game, newest first.
//
// Quick bursts are combined into one entry: a change of the same kind to the
// same player (and, for commander damage, from the same source) made within
// combine_ms of the previous change adds to the newest entry instead of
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
#define SLATE_HISTORY_NO_SOURCE 0xFF

typedef enum {
    SLATE_HIST_LIFE = 0,
    SLATE_HIST_POISON,
    SLATE_HIST_COMMANDER,
    SLATE_HIST_KIND_COUNT,
} slate_hist_kind_t;

typedef struct {
    uint8_t player;      // who changed
    uint8_t kind;        // slate_hist_kind_t
    uint8_t source;      // commander damage: the player it came from; else SLATE_HISTORY_NO_SOURCE
    int16_t delta;       // net change of this entry
    int16_t total;       // the counter's total after the change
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

void slate_history_init(slate_history_t *history, uint32_t combine_ms);
void slate_history_clear(slate_history_t *history);

// Record an applied change (pass the actual delta after clamping, and the new
// total). delta == 0 and invalid arguments are ignored. source is only used
// for SLATE_HIST_COMMANDER (it must differ from player). now_ms drives
// combining; game_time_s is stored in a new entry (a combined change keeps
// the entry's original time).
void slate_history_record(slate_history_t *history, uint8_t player, slate_hist_kind_t kind,
                          uint8_t source, int16_t delta, int16_t total, uint32_t now_ms,
                          uint32_t game_time_s);

uint16_t slate_history_count(const slate_history_t *history);

// index 0 = newest. Returns NULL if index >= count.
const slate_history_entry_t *slate_history_get(const slate_history_t *history, uint16_t index);

// Saved form (versioned, CRC-protected, magic "OSHS"): header (magic, version,
// u16 count), then 11 bytes per entry (player, kind, source, i16 delta, i16
// total, u32 time_s), oldest first, then CRC32.
#define SLATE_HISTORY_ENCODED_MAX (4 + 1 + 2 + SLATE_HISTORY_CAPACITY * 11 + 4)
size_t slate_history_encode(const slate_history_t *history, uint8_t *buf, size_t cap);
// On success replaces *history (combine state reset: the next change starts a
// new entry). *history is untouched on error.
slate_state_result_t slate_history_decode(const uint8_t *buf, size_t len,
                                          slate_history_t *history, uint32_t combine_ms);

#ifdef __cplusplus
}
#endif
