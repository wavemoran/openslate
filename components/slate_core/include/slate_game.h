// Game state for 1-4 players: life, poison and commander damage.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_MAX_PLAYERS           4
#define SLATE_LIFE_MIN              (-999)
#define SLATE_LIFE_MAX              9999    // Commander starts at 40 and can go high
#define SLATE_STARTING_LIFE_MIN     1
#define SLATE_STARTING_LIFE_MAX     999
#define SLATE_STARTING_LIFE_DEFAULT 20
#define SLATE_POISON_MAX            99
#define SLATE_POISON_LETHAL         10      // this many poison counters eliminates
#define SLATE_COMMANDER_MAX         99
#define SLATE_COMMANDER_LETHAL      21      // this much from one commander eliminates

typedef struct {
    uint8_t player_count;                                    // 1..SLATE_MAX_PLAYERS
    int16_t starting_life;
    int16_t life[SLATE_MAX_PLAYERS];
    uint8_t poison[SLATE_MAX_PLAYERS];
    // cmd[to][from]: commander damage player `to` has received from player
    // `from`. cmd[p][p] is always 0.
    uint8_t cmd[SLATE_MAX_PLAYERS][SLATE_MAX_PLAYERS];
} slate_game_t;

typedef enum {
    SLATE_ELIM_NONE = 0,
    SLATE_ELIM_LIFE,        // life <= 0
    SLATE_ELIM_POISON,      // poison >= SLATE_POISON_LETHAL
    SLATE_ELIM_COMMANDER,   // commander damage from one player >= SLATE_COMMANDER_LETHAL
} slate_elim_reason_t;

// Start a new game. Returns false (and leaves *game untouched) if the player
// count or starting life is out of range.
bool slate_game_new(slate_game_t *game, uint8_t player_count, int16_t starting_life);

// Each adjust function applies a delta clamped to the valid range and returns
// the delta actually applied (0 for no change or an invalid player), so the
// caller can record exactly what happened.
int16_t slate_game_adjust(slate_game_t *game, uint8_t player, int16_t delta);
int16_t slate_game_adjust_poison(slate_game_t *game, uint8_t player, int16_t delta);

// Commander damage `to` receives from `from` (must differ, both in play).
// Life changes by the opposite of the applied damage (damage +3 -> life -3;
// a correction of -1 gives 1 life back); life is clamped to its range.
// Returns the applied commander damage delta.
int16_t slate_game_adjust_commander(slate_game_t *game, uint8_t to, uint8_t from, int16_t delta);

// Restart with the same player count and starting life.
void slate_game_restart(slate_game_t *game);

// True if every field is within range (used to vet loaded state).
bool slate_game_is_valid(const slate_game_t *game);

slate_elim_reason_t slate_game_elimination(const slate_game_t *game, uint8_t player);
bool slate_game_eliminated(const slate_game_t *game, uint8_t player);

#ifdef __cplusplus
}
#endif
