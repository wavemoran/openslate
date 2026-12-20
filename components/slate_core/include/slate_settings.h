// User settings: global options plus one preset per player count.
//
// Designed to grow: add fields at the end and bump the saved version;
// decoding an older version fills new fields with defaults.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "slate_counting.h"
#include "slate_game.h"
#include "slate_player.h"
#include "slate_state_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_AUTO_OFF_DEFAULT_MINUTES 15
#define SLATE_TIMER_DEFAULT_MINUTES    55
#define SLATE_TIMER_MIN_MINUTES        5
#define SLATE_TIMER_MAX_MINUTES        90
#define SLATE_TIMER_STEP_MINUTES       5
#define SLATE_BRIGHTNESS_DEFAULT       60
#define SLATE_BRIGHTNESS_MIN           10
#define SLATE_BRIGHTNESS_MAX           100
#define SLATE_BRIGHTNESS_STEP          10   // valid values are multiples of this

typedef enum {
    SLATE_BATTERY_DISPLAY_OFF = 0,
    SLATE_BATTERY_DISPLAY_ICON,
    SLATE_BATTERY_DISPLAY_ICON_PERCENT,
} slate_battery_display_t;

// 2P board only: how P2's panel faces. OPPOSITE (default) turns it 180 degrees
// toward the far player; SAME draws it upright for P1, so both read it the same way.
typedef enum {
    SLATE_FACING_OPPOSITE = 0,
    SLATE_FACING_SAME,
    SLATE_FACING_COUNT
} slate_facing_t;

// Settings that depend on the number of players. Switching player count
// switches preset, so each mode keeps its own defaults.
typedef struct {
    uint8_t counting_mode;       // slate_count_mode_t; default LEFT_RIGHT
    slate_player_t players[SLATE_MAX_PLAYERS];  // only the first player_count are used
} slate_preset_t;

typedef struct {
    uint8_t brightness;          // backlight percent, MIN..MAX in steps of 10; default 60
    bool auto_off_enabled;       // default true
    uint8_t auto_off_minutes;    // one of the auto-off choices; default 10
    uint8_t battery_display;     // slate_battery_display_t; default ICON_PERCENT
    uint8_t timer_minutes;       // MIN..MAX in steps of 5; default 55
    bool timer_enabled;          // show and use the timer; default true
    uint8_t player_count;        // last used, 1..4; default 4
    bool names_shown;            // player names on the counter boards (1P to 4P); default true
    uint8_t facing_2p;           // slate_facing_t, the 2P board only; default OPPOSITE
    slate_preset_t presets[SLATE_MAX_PLAYERS];  // index = player_count - 1
} slate_settings_t;

// Defaults for one player count (1..4): left/right counting and the default
// profiles (see slate_player_default). A count out of range is ignored.
void slate_preset_defaults(slate_preset_t *preset, uint8_t player_count);
bool slate_preset_is_valid(const slate_preset_t *preset);

// Every setting and every preset to its default.
void slate_settings_defaults(slate_settings_t *settings);
// True if every field is within range (used to vet loaded settings).
bool slate_settings_is_valid(const slate_settings_t *settings);

// The preset for a player count (1..4), or NULL.
slate_preset_t *slate_settings_preset(slate_settings_t *settings, uint8_t player_count);
// Restore one mode's defaults; returns false for a count out of range.
bool slate_settings_reset_preset(slate_settings_t *settings, uint8_t player_count);

// Auto-off choices, in order: Off, then 1, 2, 5, 10, 15, 20, 30, 45, 60, 90
// minutes. One step of the whole setting (auto_off_enabled and
// auto_off_minutes): it rolls over in both directions, so + at 90 gives Off,
// + at Off gives 1, - at 1 gives Off and - at Off gives 90. A minutes value
// that is not a choice steps to the next choice in that direction. dir == 0
// changes nothing. Turning Off keeps the minutes. Only auto-off rolls over;
// brightness and the timer length stop at their ends.
void slate_settings_step_auto_off(slate_settings_t *settings, int dir);

// Step the timer duration by SLATE_TIMER_STEP_MINUTES, clamped to the range.
uint8_t slate_settings_step_timer(uint8_t minutes, int dir);

// The two quick choices of the Timer card (the most common game lengths), in
// minutes. Both are valid timer lengths, so picking one is the same as
// stepping to that value.
#define SLATE_TIMER_QUICK_COUNT 2
extern const uint8_t SLATE_TIMER_QUICK[SLATE_TIMER_QUICK_COUNT];   // { 55, 75 }
// Which quick choice a length is (0 or 1), or -1 for any other length.
int slate_settings_timer_quick_index(uint8_t minutes);

// Step the brightness by SLATE_BRIGHTNESS_STEP percent, clamped to the range.
uint8_t slate_settings_step_brightness(uint8_t percent, int dir);

// Saved form (versioned, CRC-protected, magic "OSST"):
//   version 4: version 3 plus one global byte after names_shown: facing_2p
//              (0 or 1). 422 bytes. Written by this firmware.
//   version 3: version 2 plus one global byte after player_count: names_shown
//              (0 or 1). 421 bytes.
//   version 2: the layout the board saved before names could be turned off:
//              header (5), then 7 global bytes: brightness, auto_off_enabled,
//              auto_off_minutes, battery_display, timer_minutes,
//              timer_enabled, player_count; then for each preset: counting_mode
//              and 4 profiles of name (16 bytes, NUL padded), 3 icon bytes,
//              background R, G, B, text R, G, B (25 bytes each); crc32.
// Returns bytes written, or 0 if cap is too small.
#define SLATE_SETTINGS_ENCODED_MAX 425
size_t slate_settings_encode(const slate_settings_t *settings, uint8_t *buf, size_t cap);
// Versions 2, 3 and 4 load; an older blob keeps every setting, name and color,
// and names_shown comes out true (version 2) and facing_2p OPPOSITE (versions 2 and 3). *settings is untouched on error (caller falls back to defaults).
slate_state_result_t slate_settings_decode(const uint8_t *buf, size_t len, slate_settings_t *settings);

#ifdef __cplusplus
}
#endif
