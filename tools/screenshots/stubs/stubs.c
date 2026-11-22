// Host replacements for firmware services the UI code calls, next to the stub
// headers in this folder.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "battery.h"
#include "host_hw.h"
#include "storage.h"

static int s_battery_percent = 80;

void host_battery_set(int percent)
{
    s_battery_percent = percent;
}

int battery_percent(void)
{
    return s_battery_percent;
}

// ---- storage.h: a RAM-backed key/blob store that outlives a simulated power cycle ----

#define STORE_SLOTS 8

static struct {
    char key[16];
    uint8_t data[STORAGE_BLOB_MAX];
    size_t len;
    bool used;
} s_store[STORE_SLOTS];

static int store_find(const char *key)
{
    for (int i = 0; i < STORE_SLOTS; i++) {
        if (s_store[i].used && strcmp(s_store[i].key, key) == 0) {
            return i;
        }
    }
    return -1;
}

void host_storage_clear(void)
{
    memset(s_store, 0, sizeof(s_store));
}

bool host_storage_has(const char *key)
{
    return store_find(key) >= 0;
}

void host_storage_corrupt(const char *key, host_corruption_t how)
{
    const int i = store_find(key);
    if (i < 0) {
        return;
    }
    if (how == HOST_CORRUPT_FLIP && s_store[i].len > 0) {
        s_store[i].data[s_store[i].len / 2] ^= 0x5A;
    } else if (how == HOST_CORRUPT_TRUNCATE) {
        s_store[i].len /= 2;
    } else if (how == HOST_CORRUPT_GARBAGE) {
        memset(s_store[i].data, 0xA5, s_store[i].len);
    }
}

void storage_init(void) {}

bool storage_load(const char *key, uint8_t *buf, size_t *len)
{
    const int i = store_find(key);
    if (i < 0 || s_store[i].len > *len) {
        return false;
    }
    memcpy(buf, s_store[i].data, s_store[i].len);
    *len = s_store[i].len;
    return true;
}

bool storage_save(const char *key, const uint8_t *buf, size_t len)
{
    if (len > STORAGE_BLOB_MAX || strlen(key) >= sizeof(s_store[0].key)) {
        return false;
    }
    int i = store_find(key);
    for (int k = 0; i < 0 && k < STORE_SLOTS; k++) {
        if (!s_store[k].used) {
            i = k;
        }
    }
    if (i < 0) {
        return false;
    }
    strcpy(s_store[i].key, key);
    memcpy(s_store[i].data, buf, len);
    s_store[i].len = len;
    s_store[i].used = true;
    return true;
}

// The device queues this for a task; the host writes at once (the scenes
// control time, so "after the save delay" is what they check).
void storage_save_async(const char *key, const uint8_t *buf, size_t len)
{
    storage_save(key, buf, len);
}
