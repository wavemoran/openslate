#include "slate_game.h"

#include <string.h>

static bool valid_setup(uint8_t player_count, int16_t starting_life)
{
    return player_count >= 1 && player_count <= SLATE_MAX_PLAYERS &&
           starting_life >= SLATE_STARTING_LIFE_MIN && starting_life <= SLATE_STARTING_LIFE_MAX;
}

static int32_t clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

bool slate_game_new(slate_game_t *game, uint8_t player_count, int16_t starting_life)
{
    if (!valid_setup(player_count, starting_life)) {
        return false;
    }
    memset(game, 0, sizeof(*game));
    game->player_count = player_count;
    game->starting_life = starting_life;
    for (uint8_t i = 0; i < player_count; i++) {
        game->life[i] = starting_life;
    }
    return true;
}

int16_t slate_game_adjust(slate_game_t *game, uint8_t player, int16_t delta)
{
    if (player >= game->player_count) {
        return 0;
    }
    int32_t life = clamp((int32_t)game->life[player] + delta, SLATE_LIFE_MIN, SLATE_LIFE_MAX);
    int16_t applied = (int16_t)(life - game->life[player]);
    game->life[player] = (int16_t)life;
    return applied;
}

int16_t slate_game_adjust_poison(slate_game_t *game, uint8_t player, int16_t delta)
{
    if (player >= game->player_count) {
        return 0;
    }
    int32_t poison = clamp((int32_t)game->poison[player] + delta, 0, SLATE_POISON_MAX);
    int16_t applied = (int16_t)(poison - game->poison[player]);
    game->poison[player] = (uint8_t)poison;
    return applied;
}

int16_t slate_game_adjust_commander(slate_game_t *game, uint8_t to, uint8_t from, int16_t delta)
{
    if (to >= game->player_count || from >= game->player_count || to == from) {
        return 0;
    }
    int32_t dmg = clamp((int32_t)game->cmd[to][from] + delta, 0, SLATE_COMMANDER_MAX);
    int16_t applied = (int16_t)(dmg - game->cmd[to][from]);
    game->cmd[to][from] = (uint8_t)dmg;
    slate_game_adjust(game, to, (int16_t)-applied);
    return applied;
}

void slate_game_restart(slate_game_t *game)
{
    slate_game_new(game, game->player_count, game->starting_life);
}

bool slate_game_is_valid(const slate_game_t *game)
{
    if (!valid_setup(game->player_count, game->starting_life)) {
        return false;
    }
    for (uint8_t p = 0; p < SLATE_MAX_PLAYERS; p++) {
        const bool in_play = p < game->player_count;
        if (!in_play && game->life[p] != 0) {
            return false;
        }
        if (in_play && (game->life[p] < SLATE_LIFE_MIN || game->life[p] > SLATE_LIFE_MAX)) {
            return false;
        }
        if (game->poison[p] > (in_play ? SLATE_POISON_MAX : 0)) {
            return false;
        }
        for (uint8_t f = 0; f < SLATE_MAX_PLAYERS; f++) {
            const uint8_t max = (in_play && f < game->player_count && f != p) ? SLATE_COMMANDER_MAX : 0;
            if (game->cmd[p][f] > max) {
                return false;
            }
        }
    }
    return true;
}

slate_elim_reason_t slate_game_elimination(const slate_game_t *game, uint8_t player)
{
    if (player >= game->player_count) {
        return SLATE_ELIM_NONE;
    }
    if (game->life[player] <= 0) {
        return SLATE_ELIM_LIFE;
    }
    if (game->poison[player] >= SLATE_POISON_LETHAL) {
        return SLATE_ELIM_POISON;
    }
    for (uint8_t f = 0; f < game->player_count; f++) {
        if (game->cmd[player][f] >= SLATE_COMMANDER_LETHAL) {
            return SLATE_ELIM_COMMANDER;
        }
    }
    return SLATE_ELIM_NONE;
}

bool slate_game_eliminated(const slate_game_t *game, uint8_t player)
{
    return slate_game_elimination(game, player) != SLATE_ELIM_NONE;
}
