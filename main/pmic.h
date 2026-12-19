// The AXP2101 power management chip (I2C 0x34): only what the power key needs.
#pragma once

#include "driver/i2c_master.h"
#include "esp_err.h"

// Add the PMIC to the I2C bus and check its chip id. Logs a warning if the
// chip's own "long press of the key powers off" backstop is off. An error here
// is not fatal: the app runs, it just cannot switch itself off.
esp_err_t pmic_init(i2c_master_bus_handle_t bus);

// Switch the board off now. Returns once the write is done; if it worked the
// board loses power a moment later and this call is the last thing that runs.
// Do not call it while the power key is down: the board could turn straight
// back on.
esp_err_t pmic_power_off(void);
