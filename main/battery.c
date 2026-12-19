#include "battery.h"

#include <stdatomic.h>

// Failed reads in a row before the level counts as unknown: 6 reads at the
// 10 s poll in power.c is about a minute.
#define BATTERY_STALE_FAILS 6

// One word holds both values so a reader never sees a mix of two readings:
// bit 0 = charging, the rest = percent + 1 (0 means unknown).
static _Atomic int s_packed;
static int s_fails;   // power task only

static void store(int percent, bool charging)
{
    const int p = (percent >= 0 && percent <= 100) ? percent + 1 : 0;
    atomic_store_explicit(&s_packed, (p << 1) | (charging && p ? 1 : 0), memory_order_relaxed);
}

int battery_percent(void)
{
    return (atomic_load_explicit(&s_packed, memory_order_relaxed) >> 1) - 1;
}

bool battery_charging(void)
{
    return (atomic_load_explicit(&s_packed, memory_order_relaxed) & 1) != 0;
}

void battery_update(int percent, bool charging)
{
    s_fails = 0;
    store(percent, charging);
}

void battery_update_failed(void)
{
    if (s_fails < BATTERY_STALE_FAILS && ++s_fails >= BATTERY_STALE_FAILS) {
        store(-1, false);
    }
}
