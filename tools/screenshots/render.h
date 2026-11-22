// Host rendering harness: an LVGL display the size of the panel (320x480
// native portrait), drawn into memory and put through the same rotation and
// packing code as the firmware (frame_pack.c). Scenes (scenes.c) use it to
// drive the real UI code and save PNGs.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

// Start from a clean slate: LVGL initialized, the clock at a fixed time. Call
// once per process (each scene runs in its own process).
void render_begin(void);

// Portrait or landscape, like display_set_rotation() on the device.
void render_set_landscape(bool landscape);

// Simulated time, in ms (what lv_tick_get returns).
uint32_t render_now(void);
// Move the clock forward in 10 ms steps, running LVGL at each step.
void render_advance(uint32_t ms);

// Render now and write dir/name.png (true colors, as the UI sees the screen:
// 480x320 in landscape). Also packs the frame the way the firmware sends it to
// the panel and checks that unpacking gives the same picture.
void render_set_output(const char *dir);
bool render_save(const char *name);
