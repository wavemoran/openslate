// Game state for 1-4 players: one damage counter per player.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_MAX_PLAYERS 4
#define SLATE_DAMAGE_MAX  99    // damage never has more than two digits

typedef struct {
    uint8_t player_count;                   // 1..SLATE_MAX_PLAYERS
    uint8_t damage[SLATE_MAX_PLAYERS];      // 0..SLATE_DAMAGE_MAX; unused seats stay 0
} slate_game_t;

// Start a new game with every counter at 0. Returns false (and leaves *game
// untouched) if the player count is out of range.
bool slate_game_new(slate_game_t *game, uint8_t player_count);

// Add delta to a player's damage, clamped to 0..SLATE_DAMAGE_MAX. Returns the
// delta actually applied (0 for no change or a player not in the game), so the
// caller can record exactly what happened.
int16_t slate_game_adjust(slate_game_t *game, uint8_t player, int16_t delta);

// Set every counter back to 0, keeping the player count.
void slate_game_restart(slate_game_t *game);

// True if every field is within range and unused seats are 0 (used to vet
// loaded state).
bool slate_game_is_valid(const slate_game_t *game);

#ifdef __cplusplus
}
#endif
