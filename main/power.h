// The power key. The AXP2101 owns the key, so a short press reaches the app
// through the PMIC (see docs/hardware.md): a short press means "back".
#pragma once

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
