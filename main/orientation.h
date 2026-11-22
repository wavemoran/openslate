// Landscape orientation of the board. No ESP-IDF dependencies, so the host
// screenshot harness uses the same value as the firmware.
#pragma once

#include "lvgl.h"

// Which way the board is turned for landscape play: LV_DISPLAY_ROTATION_90 or
// _270 (LVGL's convention, see lv_display_rotate_point). Which long edge is
// "near" in 1P is unverified (docs/hardware.md).
// TODO: pick the right one on the first real board.
#define BOARD_LANDSCAPE_ROTATION    LV_DISPLAY_ROTATION_90

// The landscape rotation that is the opposite of BOARD_LANDSCAPE_ROTATION: what
// a card facing a far seat uses. Always derived (add 180 degrees), never set.
#define BOARD_LANDSCAPE_ROTATION_FAR \
    ((lv_display_rotation_t)(((int)BOARD_LANDSCAPE_ROTATION + 2) % 4))

// The rotation that puts the power-off screen upright for someone at the
// power-button edge.
// TODO(device): the power button is on one short edge; pick the rotation that
// faces it on the first real board (BOARD_LANDSCAPE_ROTATION is a placeholder).
#define BOARD_POWER_EDGE_ROTATION   BOARD_LANDSCAPE_ROTATION
