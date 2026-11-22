#include "slate_state_codec.h"

#include <string.h>

#include "le.h"

static const uint8_t MAGIC[4] = { 'O', 'S', 'C', 'K' };
#define DAMAGE_OFFSET 6
#define CRC_OFFSET    10

uint32_t slate_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

size_t slate_state_encode(const slate_game_t *game, uint8_t *buf, size_t cap)
{
    if (cap < SLATE_STATE_SIZE) {
        return 0;
    }
    memcpy(buf, MAGIC, sizeof(MAGIC));
    buf[4] = SLATE_STATE_VERSION;
    buf[5] = game->player_count;
    memcpy(buf + DAMAGE_OFFSET, game->damage, SLATE_MAX_PLAYERS);
    slate_put_u32(buf + CRC_OFFSET, slate_crc32(buf, CRC_OFFSET));
    return SLATE_STATE_SIZE;
}

slate_state_result_t slate_state_decode(const uint8_t *buf, size_t len, slate_game_t *game)
{
    if (len != SLATE_STATE_SIZE) {
        return SLATE_STATE_ERR_SIZE;
    }
    if (memcmp(buf, MAGIC, sizeof(MAGIC)) != 0) {
        return SLATE_STATE_ERR_MAGIC;
    }
    if (buf[4] != SLATE_STATE_VERSION) {
        return SLATE_STATE_ERR_VERSION;
    }
    if (slate_get_u32(buf + CRC_OFFSET) != slate_crc32(buf, CRC_OFFSET)) {
        return SLATE_STATE_ERR_CRC;
    }
    slate_game_t decoded = { .player_count = buf[5] };
    memcpy(decoded.damage, buf + DAMAGE_OFFSET, SLATE_MAX_PLAYERS);
    if (!slate_game_is_valid(&decoded)) {
        return SLATE_STATE_ERR_INVALID;
    }
    *game = decoded;
    return SLATE_STATE_OK;
}
