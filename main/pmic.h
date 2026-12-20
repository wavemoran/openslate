// The AXP2101 power management chip (I2C 0x34): only what the power key needs.
#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

// Add the PMIC to the I2C bus and check its chip id. A second call after a
// success does nothing (returns ESP_OK). Logs a warning if the
// chip's own "long press of the key powers off" backstop is off. An error here
// is not fatal: the app runs, it just cannot switch itself off.
esp_err_t pmic_init(i2c_master_bus_handle_t bus);

// Switch the board off now. Returns once the write is done; if it worked the
// board loses power a moment later and this call is the last thing that runs.
// Do not call it while the power key is down: the board could turn straight
// back on.
esp_err_t pmic_power_off(void);

typedef struct {
    bool present;    // a battery is connected
    int percent;     // fuel gauge, 0-100; -1 if no battery or the value is not valid
    bool usb;        // VBUS is good (USB power is connected)
    bool charging;   // the charger is charging the battery
} pmic_battery_t;

// Read the battery state (read-only: it writes no register). *out is written
// only on success. Does not log; the caller decides what a failure means.
// Do not call it while the touch controller is being read: traffic on the
// shared I2C bus garbles touch reads (see docs/hardware.md).
esp_err_t pmic_read_battery(pmic_battery_t *out);

// The power-on source register (0x20), one bit per source: bit 0 PWR key, bit 2
// VBUS inserted (slate_charge_mode.h). Read-only. *out is written only on success.
esp_err_t pmic_power_on_source(uint8_t *out);

// Whether VBUS is good right now (one register read, so it is cheap enough to
// poll once a second). *out is written only on success.
esp_err_t pmic_vbus_good(bool *out);
