// Saved game state, plus the CRC and result codes shared by every saved
// format. Versioned and CRC-protected, so a corrupt or foreign blob is
// rejected instead of loaded.
//
// Version 1 layout (little-endian, 41 bytes):
//   0  magic "OSCK"
//   4  version (1)
//   5  player_count
//   6  preset_index (0..3, the settings preset the game was started from)
//   7  starting_life  (int16)
//   9  life[0..3]     (int16 x SLATE_MAX_PLAYERS)
//   17 poison[0..3]   (uint8 x 4)
//   21 cmd[to][from]  (uint8 x 16, row-major)
//   37 crc32 of bytes 0..36 (IEEE 802.3)
// Never change a released layout: add a new version and keep decoding the old.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "slate_game.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_STATE_VERSION   1
#define SLATE_STATE_SIZE      41

typedef enum {
    SLATE_STATE_OK = 0,
    SLATE_STATE_ERR_SIZE,
    SLATE_STATE_ERR_MAGIC,
    SLATE_STATE_ERR_VERSION,
    SLATE_STATE_ERR_CRC,
    SLATE_STATE_ERR_INVALID,
} slate_state_result_t;

// Encode into buf. Returns bytes written, or 0 if cap is too small.
size_t slate_state_encode(const slate_game_t *game, uint8_t preset_index, uint8_t *buf, size_t cap);

// Decode and validate. *game and *preset_index are only written on SLATE_STATE_OK.
slate_state_result_t slate_state_decode(const uint8_t *buf, size_t len, slate_game_t *game,
                                        uint8_t *preset_index);

uint32_t slate_crc32(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif
