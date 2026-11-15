#include "slate_state_codec.h"

#include <string.h>

#include "le.h"

static const uint8_t MAGIC[4] = { 'O', 'S', 'C', 'K' };
#define CRC_OFFSET   37
#define LIFE_OFFSET  9
#define POISON_OFFSET 17
#define CMD_OFFSET   21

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

size_t slate_state_encode(const slate_game_t *game, uint8_t preset_index, uint8_t *buf, size_t cap)
{
    if (cap < SLATE_STATE_SIZE) {
        return 0;
    }
    memcpy(buf, MAGIC, sizeof(MAGIC));
    buf[4] = SLATE_STATE_VERSION;
    buf[5] = game->player_count;
    buf[6] = preset_index;
    slate_put_u16(buf + 7, (uint16_t)game->starting_life);
    for (int p = 0; p < SLATE_MAX_PLAYERS; p++) {
        slate_put_u16(buf + LIFE_OFFSET + 2 * p, (uint16_t)game->life[p]);
        buf[POISON_OFFSET + p] = game->poison[p];
        for (int f = 0; f < SLATE_MAX_PLAYERS; f++) {
            buf[CMD_OFFSET + SLATE_MAX_PLAYERS * p + f] = game->cmd[p][f];
        }
    }
    slate_put_u32(buf + CRC_OFFSET, slate_crc32(buf, CRC_OFFSET));
    return SLATE_STATE_SIZE;
}

slate_state_result_t slate_state_decode(const uint8_t *buf, size_t len, slate_game_t *game,
                                        uint8_t *preset_index)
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
    if (buf[6] >= SLATE_MAX_PLAYERS) {
        return SLATE_STATE_ERR_INVALID;
    }
    slate_game_t decoded = {
        .player_count = buf[5],
        .starting_life = (int16_t)slate_get_u16(buf + 7),
    };
    for (int p = 0; p < SLATE_MAX_PLAYERS; p++) {
        decoded.life[p] = (int16_t)slate_get_u16(buf + LIFE_OFFSET + 2 * p);
        decoded.poison[p] = buf[POISON_OFFSET + p];
        for (int f = 0; f < SLATE_MAX_PLAYERS; f++) {
            decoded.cmd[p][f] = buf[CMD_OFFSET + SLATE_MAX_PLAYERS * p + f];
        }
    }
    if (!slate_game_is_valid(&decoded)) {
        return SLATE_STATE_ERR_INVALID;
    }
    *game = decoded;
    *preset_index = buf[6];
    return SLATE_STATE_OK;
}
