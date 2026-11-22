// Settable stand-ins for the hardware the UI reads on the host.
#pragma once

// Battery percent that battery_percent() returns (-1: unknown).
void host_battery_set(int percent);
