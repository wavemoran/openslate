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

// Simulate a power cycle: tear the UI down and LVGL with it, then start LVGL
// again (new display and touch device, clock back at its start). The storage
// stub keeps its contents. The scene then calls counter_init and ui_start again.
void render_power_cycle(void);

// Like display_set_rotation() on the device: any of the four rotations.
void render_set_rotation(lv_display_rotation_t rotation);
// Portrait (rotation 0) or the normal landscape.
void render_set_landscape(bool landscape);

// The scripted touch devices, one per finger (set up by render_begin); pass
// them to ui_start. Like the board they are in event mode, read by one timer.
#define RENDER_FINGERS 2
lv_indev_t *const *render_indevs(void);

// Simulated time, in ms (what lv_tick_get returns).
uint32_t render_now(void);
// Move the clock forward in 10 ms steps, running LVGL at each step.
void render_advance(uint32_t ms);

// Render now and write dir/name.png (true colors, as the UI sees the screen:
// 480x320 in landscape). Also packs the frame the way the firmware sends it to
// the panel and checks that unpacking gives the same picture.
void render_set_output(const char *dir);
bool render_save(const char *name);

// Jump the clock forward in one step (long waits, like a timer running for
// minutes) and run LVGL once.
void render_jump(uint32_t ms);

// Touch input. Positions are in screen pixels as the UI sees them (480x320 in
// landscape); the touch is read on the next LVGL step.
void touch_down(int32_t x, int32_t y);
void touch_move(int32_t x, int32_t y);
void touch_up(void);
// The same for finger 0 or 1 (the second finger is touch device 1).
void touch_finger_down(int finger, int32_t x, int32_t y);
void touch_finger_move(int finger, int32_t x, int32_t y);
void touch_finger_up(int finger);
// Press, hold for ms, release, then let ms settle_ms pass.
void touch_hold(int32_t x, int32_t y, uint32_t ms, uint32_t settle_ms);
// A 60 ms press, then settle_ms.
void touch_tap(int32_t x, int32_t y, uint32_t settle_ms);
