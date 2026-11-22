// Turn a rendered LVGL frame into the panel's native portrait scanlines.
// No ESP-IDF dependencies, so the host screenshot harness runs the same code.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

#define FRAME_NATIVE_W 320
#define FRAME_NATIVE_H 480

// Copy native rows y0 .. y0 + rows - 1 (FRAME_NATIVE_W pixels each) of the
// panel image into dst, from `src`: the full LVGL frame (RGB565), which is
// FRAME_NATIVE_W x FRAME_NATIVE_H for LV_DISPLAY_ROTATION_0 and _180, and
// FRAME_NATIVE_H x FRAME_NATIVE_W for _90 and _270 (LVGL's own convention, see
// lv_display_rotate_point). With `swap_bytes` the pixels come out big-endian,
// as the panel wants them.
void frame_pack_strip(const uint16_t *src, lv_display_rotation_t rotation, int y0, int rows,
                      uint16_t *dst, bool swap_bytes);
