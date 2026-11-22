// Landscape orientation of the board. No ESP-IDF dependencies, so the host
// screenshot harness uses the same value as the firmware.
#pragma once

#include "lvgl.h"

// Which way the board is turned for landscape play: LV_DISPLAY_ROTATION_90 or
// _270 (LVGL's convention, see lv_display_rotate_point). Which long edge is
// "near" in 1P is unverified (docs/hardware.md).
// TODO: pick the right one on the first real board.
#define BOARD_LANDSCAPE_ROTATION    LV_DISPLAY_ROTATION_90
