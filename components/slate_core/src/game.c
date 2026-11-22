#include "slate_game.h"

#include <string.h>

bool slate_game_new(slate_game_t *game, uint8_t player_count)
{
    if (player_count < 1 || player_count > SLATE_MAX_PLAYERS) {
        return false;
    }
    memset(game, 0, sizeof(*game));
    game->player_count = player_count;
    return true;
}

int16_t slate_game_adjust(slate_game_t *game, uint8_t player, int16_t delta)
{
    if (player >= game->player_count) {
        return 0;
    }
    int32_t damage = (int32_t)game->damage[player] + delta;
    if (damage < 0) {
        damage = 0;
    } else if (damage > SLATE_DAMAGE_MAX) {
        damage = SLATE_DAMAGE_MAX;
    }
    const int16_t applied = (int16_t)(damage - game->damage[player]);
    game->damage[player] = (uint8_t)damage;
    return applied;
}

void slate_game_restart(slate_game_t *game)
{
    memset(game->damage, 0, sizeof(game->damage));
}

bool slate_game_is_valid(const slate_game_t *game)
{
    if (game->player_count < 1 || game->player_count > SLATE_MAX_PLAYERS) {
        return false;
    }
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        const uint8_t max = i < game->player_count ? SLATE_DAMAGE_MAX : 0;
        if (game->damage[i] > max) {
            return false;
        }
    }
    return true;
}
