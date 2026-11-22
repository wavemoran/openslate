// The power key. The AXP2101 owns the key, so a short press reaches the app
// through the PMIC (see docs/hardware.md): a short press means "back".
#pragma once

#include <stdbool.h>

// Start watching the power key. Stub for now.
// TODO(device): poll the AXP2101 over I2C (the TCA9554 INT and the PMIC IRQ are
// not wired to the ESP32, so there is no interrupt to wait on). Read the IRQ
// status registers (or EXIO6, high while the key is pressed) a few times a
// second from a low-priority task, clear the "short press" bit and call
// power_short_press() for each one. Long press is handled by the PMIC itself.
void power_start(void);

// A short press of the power key was seen. Callable from any task: it takes the
// LVGL lock and calls ui_back() on the LVGL task. The AXP2101 poll calls this.
void power_short_press(void);

// Save everything unsaved (the game, history, timer and settings) before the
// device powers off. Callable from any task; it writes on the calling task and
// returns when the data is in flash. power_hold_progress calls it when a hold
// begins; call it again from the real power-off sequence.
// TODO(device): wire it into the AXP2101 power-off sequence.
void power_prepare_off(void);

// The AXP2101 poll reports how far the power key has been held (0..1, where 1
// means the PMIC powers off); 0 or less means it was let go. Callable from any
// task: it takes the LVGL lock and shows or hides the power-off screen.
// TODO(device): call it from the AXP2101 poll task.
void power_hold_progress(float progress);

// Show (or update) the charging screen while the device is off and plugged in,
// or hide it. Callable from any task.
// TODO(device): call it from the AXP2101 poll task on charger and fuel-gauge changes.
void power_charging_screen(bool show, int percent, bool charging);
