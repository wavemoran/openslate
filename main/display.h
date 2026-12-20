#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_io_expander.h"
#include "lvgl.h"

// Bring up the shared I2C bus, the TCA9554 expander (resets the LCD and touch
// through EXIO1), the AXS15231B QSPI panel, LVGL and the polled touch input.
// The backlight stays off until display_set_brightness() is called, so the
// first frame can be drawn before the screen lights up. The LVGL display is
// 320x480 native portrait. Fills in the LVGL touch input devices, one per
// finger (the controller reports two fingers, by id 0 and 1): touch[i] follows
// finger i. They are in event mode, driven by one timer that reads the
// controller once per period.
#define DISPLAY_TOUCH_COUNT 2
void display_init(lv_indev_t *touch[DISPLAY_TOUCH_COUNT]);

// Backlight brightness, 0-100 %.
void display_set_brightness(int percent);

// Drive the backlight pin low as a plain GPIO and hold it, so it stays dark
// through a restart (esp_restart) or a reset. display_init releases the hold
// (always, whatever the reset reason). Call it with the brightness at 0, right
// before esp_restart.
void display_backlight_hold_off(void);

// Turn the display: LV_DISPLAY_ROTATION_0 / _180 are portrait (320x480), _90 /
// _270 landscape (480x320). BOARD_LANDSCAPE_ROTATION is the normal landscape
// (orientation.h). LVGL rotates in software and maps touch coordinates itself.
// Takes the LVGL lock; call from any task but the LVGL task's own callbacks.
void display_set_rotation(lv_display_rotation_t rotation);

// Light the panel with what is drawn: flush it now (takes the LVGL lock itself,
// do not hold it), wait PANEL_SETTLE_MS (60 ms) for the panel to scan the frame
// and settle, then set the brightness. Use it for every first frame after the
// light was off (boot screen, charging screen, recovery from a failed power-off).
void display_show_first_frame(int percent);

// Draw and send one frame now (call with the LVGL lock held) and wait until
// the panel has it. Use it before the first display_set_brightness().
void display_flush_now(void);

// The shared I2C bus (SDA 8, SCL 7), for the AXP2101 and the other devices.
i2c_master_bus_handle_t display_i2c_bus(void);

// The TCA9554 expander (EXIO levels: power key, TP/RTC/AXP interrupts).
esp_io_expander_handle_t display_io_expander(void);

// True while any finger is down (as the touch logic sees it). Written on the LVGL
// task, safe to read from any task. The power task polls the key less often
// while it is true, because that poll garbles touch reads.
bool display_touch_active(void);

// The time (ms, the same clock as power.c's now_ms: esp_timer in ms, wraps at
// 2^32) of the last touch read that saw a finger down; 0 before the first
// touch. Written on the LVGL task, safe to read from any task. Unlike
// display_touch_active() it catches a quick tap between two polls. A reader
// can see a time slightly newer than a `now` it read just before.
uint32_t display_last_touch_ms(void);
