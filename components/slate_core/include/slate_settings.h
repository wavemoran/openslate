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
#include "slate_layout.h"
#include "slate_player.h"
#include "slate_state_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_AUTO_OFF_DEFAULT_MINUTES 10
#define SLATE_TIMER_DEFAULT_MINUTES    55
#define SLATE_TIMER_MIN_MINUTES        5
#define SLATE_TIMER_MAX_MINUTES        180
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

// Settings that depend on the number of players. Switching player count
// switches preset, so each mode keeps its own defaults.
typedef struct {
    int16_t starting_life;       // SLATE_STARTING_LIFE_MIN..MAX
    uint8_t counting_mode;       // slate_count_mode_t
    slate_player_t players[SLATE_MAX_PLAYERS];  // only the first player_count are used
} slate_preset_t;

typedef struct {
    bool auto_off_enabled;       // default true
    uint8_t auto_off_minutes;    // one of the auto-off choices; default 10
    uint8_t timer_minutes;       // SLATE_TIMER_MIN..MAX in steps of 5; default 55
    bool timer_enabled;          // show and use the timer; default true
    uint8_t battery_display;     // slate_battery_display_t; default ICON
    uint8_t brightness;          // backlight percent, MIN..MAX in steps of 10; default 60
    uint8_t layout_3p;           // slate_layout_3p_t; default TOP_SINGLE
    uint8_t repeat_step;         // life per hold-repeat: 1 or 5; default 1
    slate_preset_t presets[SLATE_MAX_PLAYERS];  // index = player_count - 1
} slate_settings_t;

// Defaults for one player count (1..4): starting life 20 for 1-2 players and
// 40 for 3-4 (Commander pods), up/down counting, default profiles. A count out
// of range is ignored.
void slate_preset_defaults(slate_preset_t *preset, uint8_t player_count);
bool slate_preset_is_valid(const slate_preset_t *preset);

void slate_settings_defaults(slate_settings_t *settings);
bool slate_settings_is_valid(const slate_settings_t *settings);

// The preset for a player count (1..4), or NULL.
slate_preset_t *slate_settings_preset(slate_settings_t *settings, uint8_t player_count);
// Restore one mode's defaults; returns false for a count out of range.
bool slate_settings_reset_preset(slate_settings_t *settings, uint8_t player_count);

// Auto-off choices, in minutes: 1, 2, 5, 10, 15, 20, 30, 45, 60.
// Step to the next (dir > 0) or previous (dir < 0) choice, clamped at the
// ends. A value that isn't a choice steps to the nearest choice in that
// direction; dir == 0 snaps to the nearest choice.
uint8_t slate_settings_step_auto_off(uint8_t minutes, int dir);

// Step the timer duration by SLATE_TIMER_STEP_MINUTES, clamped to the range.
uint8_t slate_settings_step_timer(uint8_t minutes, int dir);

// Step the brightness by SLATE_BRIGHTNESS_STEP percent, clamped to the range.
uint8_t slate_settings_step_brightness(uint8_t percent, int dir);

// Step the starting life by 1, clamped to SLATE_STARTING_LIFE_MIN..MAX.
int16_t slate_settings_step_starting_life(int16_t life, int dir);

// Saved form (versioned, CRC-protected, magic "OSST"):
//   version 1: header (5), auto_off_enabled, auto_off_minutes, timer_minutes,
//              timer_enabled, battery_display, brightness, layout_3p,
//              repeat_step (8 bytes), then for each preset: starting_life
//              (i16), counting_mode, and 4 profiles of name (12 bytes, NUL
//              padded), icon, color R, G, B (16 bytes each); crc32.
#define SLATE_SETTINGS_ENCODED_MAX 288
size_t slate_settings_encode(const slate_settings_t *settings, uint8_t *buf, size_t cap);
// *settings is untouched on error (caller falls back to defaults).
slate_state_result_t slate_settings_decode(const uint8_t *buf, size_t len, slate_settings_t *settings);

#ifdef __cplusplus
}
#endif
