// Landscape orientation of the board. No ESP-IDF dependencies, so the host
// screenshot harness uses the same value as the firmware.
#pragma once

#include "lvgl.h"

// Which way the board is turned for landscape play: LV_DISPLAY_ROTATION_90 or
// _270 (LVGL's convention, see lv_display_rotate_point). Verified on the first
// board: upright for the long edge with the side buttons, with the USB-C on the
// player's left (docs/hardware.md).
#define BOARD_LANDSCAPE_ROTATION    LV_DISPLAY_ROTATION_90

// The landscape rotation that is the opposite of BOARD_LANDSCAPE_ROTATION: what
// a card facing a far seat uses. Always derived (add 180 degrees), never set.
#define BOARD_LANDSCAPE_ROTATION_FAR \
    ((lv_display_rotation_t)(((int)BOARD_LANDSCAPE_ROTATION + 2) % 4))

// The rotation that puts the power-off screen upright for someone at the
// power-button edge. PWR is on the near long edge (verified on the first
// board), so it is the near landscape rotation.
#define BOARD_POWER_EDGE_ROTATION   BOARD_LANDSCAPE_ROTATION
