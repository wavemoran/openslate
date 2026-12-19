// Battery level for the counter's indicator. The power task writes it (from
// the PMIC fuel gauge, see power.c); the LVGL task reads it.
#pragma once

#include <stdbool.h>

// Battery charge in percent (0-100), or -1 if unknown (then no indicator shows).
int battery_percent(void);

// True while the charger is charging the battery. False if unknown.
bool battery_charging(void);

// Store a good reading (percent -1 if there is no battery). Power task only.
void battery_update(int percent, bool charging);

// A read failed: keep the old value, but after about a minute of failures
// (BATTERY_STALE_FAILS reads) the level becomes unknown. Power task only.
void battery_update_failed(void);
