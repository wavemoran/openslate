// Owns the game, its history, the timer and the settings, and decides when they
// would be saved. Persistence is a later step: the places that will load and
// save are marked TODO(persistence), and the save policy is already wired, so a
// storage module only has to plug in there.
// Call everything from the LVGL task (or while holding the LVGL lock), except
// counter_init.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "slate_game.h"
#include "slate_history.h"
#include "slate_player.h"
#include "slate_settings.h"
#include "slate_timer.h"

// Settings and a new game with the settings' player count (all in RAM for now).
void counter_init(void);

const slate_game_t *counter_game(void);

// The seat's profile (name, icons, colors) from the preset of the current
// player count, and the counting mode of that preset.
const slate_player_t *counter_player(uint8_t seat);
slate_count_mode_t counter_counting_mode(void);
// Store a seat's profile (the player card's Done) in the preset of the current
// player count. Returns false (and changes nothing) for a seat beyond the
// player count or a profile that is not valid (slate_player_is_valid).
bool counter_set_player(uint8_t seat, const slate_player_t *player, uint32_t now_ms);

// Change a player's damage (clamped to 0..99) and record the change in the
// history with the game time. Returns the delta actually applied (0 for none).
int16_t counter_adjust(uint8_t player, int16_t delta, uint32_t now_ms);

// Start a new game at 0 with this many players: clears the history and resets
// the timer to the duration from the settings. The count becomes the settings'
// last used player count.
void counter_new_game(uint8_t player_count, uint32_t now_ms);

// Reset the game in place (the Reset card): damage to 0, history cleared, the
// timer back to its length and paused. Players, names, icons and colors stay.
void counter_reset_game(uint32_t now_ms);

const slate_history_t *counter_history(void);

const slate_timer_t *counter_timer(void);
// Start (from idle or paused) or pause.
void counter_timer_toggle(uint32_t now_ms);
void counter_timer_reset(uint32_t now_ms);
// Turn the timer on or off (a setting). Turning it off also resets it.
void counter_set_timer_enabled(bool enabled, uint32_t now_ms);

const slate_settings_t *counter_settings(void);
// Validate and store the settings. Returns false (and changes nothing) if they
// are invalid.
bool counter_set_settings(const slate_settings_t *settings, uint32_t now_ms);

// Call about once a second: runs the save policy.
void counter_poll(uint32_t now_ms);
// True while a change is waiting for counter_poll to save it.
bool counter_save_pending(void);
// Save everything unsaved now (before power-off).
void counter_flush(uint32_t now_ms);
