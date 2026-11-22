// Settable stand-ins for the hardware the UI reads on the host.
#pragma once

#include <stdbool.h>

// Battery percent that battery_percent() returns (-1: unknown).
void host_battery_set(int percent);

// The storage stub (storage.h in RAM). Cleared by render_begin; it survives
// render_power_cycle, like flash survives a reboot.
void host_storage_clear(void);
bool host_storage_has(const char *key);
typedef enum {
    HOST_CORRUPT_FLIP,       // one byte changed (the CRC catches it)
    HOST_CORRUPT_TRUNCATE,   // half the bytes
    HOST_CORRUPT_GARBAGE,    // all bytes 0xA5
} host_corruption_t;
void host_storage_corrupt(const char *key, host_corruption_t how);
