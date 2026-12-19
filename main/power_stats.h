// Development aid (CONFIG_OPENSLATE_POWER_STATS): a label on the top layer
// showing how much of the time the chip spent in light sleep, since the last
// update (every 5 s) and since boot. Needs CONFIG_PM_PROFILING (the option
// selects it). Compiled out by default.
#pragma once

#include "sdkconfig.h"

#if CONFIG_OPENSLATE_POWER_STATS
// Create the label and its timer. Call after ui_start.
void power_stats_start(void);
#else
static inline void power_stats_start(void) {}
#endif
