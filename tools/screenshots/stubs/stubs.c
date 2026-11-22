// Host replacements for firmware services the UI code calls, next to the stub
// headers in this folder.
#include "battery.h"
#include "host_hw.h"

static int s_battery_percent = 80;

void host_battery_set(int percent)
{
    s_battery_percent = percent;
}

int battery_percent(void)
{
    return s_battery_percent;
}
