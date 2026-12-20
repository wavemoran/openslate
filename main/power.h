// The power key. The AXP2101 owns the key's power-on and its long-press
// backstop; the app watches the key level itself (see docs/hardware.md): a
// short press means "back", a hold of 0.5 s shows the power-off screen, and a
// hold of 2 s saves, turns the backlight off and cuts power once the key is
// let go.
#pragma once

#include <stdbool.h>

// Start the AXP2101 and a low-priority task that polls the key (EXIO6, high
// while pressed) every 50 ms when idle (20 ms once a sample differs or a press
// is in progress, 100 ms while a finger is down): the TCA9554 INT and the PMIC IRQ are not wired
// to the ESP32, so there is no interrupt to wait on. The task calls
// power_short_press, power_hold_progress and power_prepare_off, then writes
// the PMIC power-off bit. About once a second, while the key is idle and no
// finger is down, it also checks auto-off (slate_auto_off): after the saved idle
// time with no touch or key press, and no running game timer, it saves and
// switches off like a hold. If the PMIC is missing the app still runs, but it
// cannot switch itself off.
void power_start(void);

// Turn on automatic frequency scaling (240 MHz while anything runs, 40 MHz
// idle) and light sleep between events. Call it last, after power_start and
// the UI are up. First it keeps the pins this board drives active in sleep
// (panel SPI, I2C, backlight), so the panel never sees clock garbage and the
// I2C lines stay high. A failure is logged and the app goes on without sleep.
// There is no wake source for touch or key: everything is polled, so the chip
// wakes on the RTOS tick timer for the next poll. No light sleep while a USB
// host is attached (CONFIG_USJ_NO_AUTO_LS_ON_CONNECTION). Charging mode
// (charge_mode.h) calls it too, once the PMIC is up; a second call after a
// success does nothing.
void power_sleep_enable(void);

// A short press of the power key was seen. Callable from any task: it takes the
// LVGL lock (waits for it) and calls ui_back() on the LVGL task.
void power_short_press(void);

// Save everything unsaved (the game, history, timer and settings) before the
// device powers off. Callable from any task; it writes on the calling task and
// returns when the data is in flash. It waits about a second for the LVGL
// lock, then gives up without saving so a hung UI cannot stop the power-off.
// power_hold_progress calls it when a hold begins, and the power task calls it
// again when the hold is done.
void power_prepare_off(void);

// How far the power key has been held (0..1, where 1 means power off); 0 or
// less means it was let go. Callable from any task: it takes the LVGL lock and
// shows or hides the power-off screen. Showing is dropped if the lock is busy
// (the next call shows it); hiding waits for the lock. The save at the start of
// a hold runs once per hold.
void power_hold_progress(float progress);

// Read the power key level (EXIO6, true = pressed). On failure it returns false
// and leaves *pressed alone; it logs the first failure of a run. Callable from
// any task once display_init is done.
bool power_read_key(bool *pressed);
