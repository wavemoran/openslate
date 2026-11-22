#include "battery.h"

int battery_percent(void)
{
    // TODO(battery): read the AXP2101 fuel gauge (or the ADC through
    // slate_battery_filter_update) once the battery module exists.
    return 80;
}
