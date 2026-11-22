// Saved game state, plus the CRC and result codes shared by every saved
// format. Versioned and CRC-protected, so a corrupt or foreign blob is
// rejected instead of loaded.
//
// Version 1 layout (little-endian, 14 bytes):
//   0  magic "OSCK"
//   4  version (1)
//   5  player_count
//   6  damage[0..3]   (uint8 x SLATE_MAX_PLAYERS)
//   10 crc32 of bytes 0..9 (IEEE 802.3)
// Never change a released layout: add a new version and keep decoding the old.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "slate_game.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_STATE_VERSION   1
#define SLATE_STATE_SIZE      14

typedef enum {
    SLATE_STATE_OK = 0,
    SLATE_STATE_ERR_SIZE,
    SLATE_STATE_ERR_MAGIC,
    SLATE_STATE_ERR_VERSION,
    SLATE_STATE_ERR_CRC,
    SLATE_STATE_ERR_INVALID,
} slate_state_result_t;

// Encode into buf. Returns bytes written, or 0 if cap is too small.
size_t slate_state_encode(const slate_game_t *game, uint8_t *buf, size_t cap);

// Decode and validate. *game is only written on SLATE_STATE_OK.
slate_state_result_t slate_state_decode(const uint8_t *buf, size_t len, slate_game_t *game);

// CRC-32 (IEEE 802.3) of data, as used by every saved format.
uint32_t slate_crc32(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif
