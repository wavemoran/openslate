// Screen layout for 1-4 players. The board lies flat between the players, so
// each panel's content is rotated to face the seat it belongs to.
//
// Rotation is in degrees clockwise: 0 is upright for a player at the bottom
// edge, 180 for the top edge, 90 for a player at the left edge (their "up"
// points to the right of the screen), 270 for the right edge.
//
// Player indices follow clockwise seating order starting from the player
// facing the "single" panel (or the top-left seat in the 4-player layout):
//   1P: 0 full screen
//   2P: 0 top (180), 1 bottom (0)
//   3P TOP_SINGLE:    0 top (180), 1 bottom-right (270), 2 bottom-left (90)
//   3P BOTTOM_SINGLE: 0 bottom (0), 1 top-left (90), 2 top-right (270)
//   4P: 0 top-left (90), 1 top-right (270), 2 bottom-right (270), 3 bottom-left (90)
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "slate_game.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SLATE_LAYOUT_3P_TOP_SINGLE = 0,     // one player on top, two below
    SLATE_LAYOUT_3P_BOTTOM_SINGLE,      // two players on top, one below
    SLATE_LAYOUT_3P_COUNT,
} slate_layout_3p_t;

typedef struct {
    int16_t x, y, w, h;   // screen rectangle
    uint16_t rotation;    // 0, 90, 180 or 270
} slate_panel_t;

typedef struct {
    uint8_t player_count;
    slate_panel_t panel[SLATE_MAX_PLAYERS];
} slate_layout_t;

// Fill *layout for a width x height screen with `gap` pixels between panels.
// Works for any size. Returns false (layout untouched) if the player count or
// variant is invalid, the screen is empty, gap is negative, or the gap leaves
// a panel less than 1 pixel wide or tall.
bool slate_layout_compute(slate_layout_t *layout, int16_t width, int16_t height,
                          uint8_t player_count, slate_layout_3p_t variant, int16_t gap);

// Player whose panel contains the screen point, or -1 (gap or outside).
int slate_layout_hit(const slate_layout_t *layout, int16_t x, int16_t y);

// Convert a screen point to the player's own frame: origin at the top-left as
// the player sees it, x to their right, y down. *lw and *lh receive the
// frame's size (width and height swap for 90/270). The point may lie outside
// the panel (coordinates then fall outside 0..lw-1 / 0..lh-1), so a drag that
// leaves the panel keeps working. Returns false for an invalid player.
bool slate_layout_to_local(const slate_layout_t *layout, uint8_t player, int16_t x, int16_t y,
                           int16_t *lx, int16_t *ly, int16_t *lw, int16_t *lh);

#ifdef __cplusplus
}
#endif
