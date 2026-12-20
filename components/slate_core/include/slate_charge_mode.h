// Charging mode: the board was switched off, USB was plugged in, and the PMIC
// powered it on by itself. The app then shows the charging screen instead of
// starting the game. This module holds the decisions only (no hardware, no
// clock of its own: time is passed in, uint32_t wraparound is handled).
//
// 1. slate_charge_mode_should_start: at startup, charging mode or a normal
//    start. Any doubt is a normal start.
// 2. slate_charge_mode_t: while the screen shows, turns samples of the key and
//    of VBUS into START (leave charging mode and start the game) and
//    POWER_OFF (USB is gone: switch off).
// 3. slate_charge_state: which wording and blinking the screen shows.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "slate_power_key.h"

#ifdef __cplusplus
extern "C" {
#endif

// AXP2101 register 0x20, the power-on source (one bit each). Only these two
// are used.
#define SLATE_CHARGE_SRC_PWR_KEY  0x01   // bit 0: the PWR key switched it on
#define SLATE_CHARGE_SRC_VBUS     0x04   // bit 2: VBUS was inserted

// What the startup knows. A failed read is reported as its _ok flag false (the
// other fields of that read are then ignored).
typedef struct {
    bool power_on_reset;    // esp_reset_reason() == ESP_RST_POWERON
    bool pmic_ok;           // the PMIC answered with the right chip id
    bool source_ok;         // the power-on source register was read
    uint8_t source;         // that register
    bool battery_ok;        // the battery state was read
    bool vbus_good;         // VBUS is good now
    bool battery_present;
    int percent;            // fuel gauge, 0..100; -1 if not valid
} slate_charge_start_t;

// True for charging mode: a power-on reset (flashing and every other reset
// start the game), the PMIC says USB switched the board on and the key did
// not, USB is good now, and the battery is present with a valid percent.
bool slate_charge_mode_should_start(const slate_charge_start_t *in);

typedef enum {
    SLATE_CHARGE_EVENT_NONE = 0,
    SLATE_CHARGE_EVENT_START,       // leave charging mode: start the game normally
    SLATE_CHARGE_EVENT_POWER_OFF,   // write the PMIC power-off now, then call slate_charge_mode_off_attempted
} slate_charge_event_t;

// Failed or good reads of VBUS needed before switching off: this many unplugged
// reads in a row (a failed read breaks the run).
#define SLATE_CHARGE_UNPLUGGED_READS  2
// After an attempt the board should be gone at once. If it is still running,
// POWER_OFF comes again after this long (on the next VBUS sample).
#define SLATE_CHARGE_OFF_RETRY_MS     3000

typedef struct {
    slate_power_key_t key;
    uint8_t unplugged_reads;   // unplugged reads in a row
    bool off_tried;            // POWER_OFF was acted on and the board still runs
    uint32_t retry_ms;         // time of the next POWER_OFF
} slate_charge_mode_t;

void slate_charge_mode_init(slate_charge_mode_t *m);

// One sample of the key level (true = pressed), on the key poll rate
// (slate_power_key_poll_ms). START when a press is confirmed by the debounce
// (on press, not release). A key already down at the first sample is ignored
// until it is let go.
slate_charge_event_t slate_charge_mode_key(slate_charge_mode_t *m, bool pressed, uint32_t now_ms);

// One VBUS sample, about once a second. read_ok false means the read failed:
// that is not "unplugged". POWER_OFF after SLATE_CHARGE_UNPLUGGED_READS
// unplugged reads in a row, and again every SLATE_CHARGE_OFF_RETRY_MS after an
// attempt. If VBUS is good again after an attempt: START (the board is not
// going off, so run normally). The caller must not write the power-off while
// the key is down: it skips the call, and the event comes again next sample.
slate_charge_event_t slate_charge_mode_vbus(slate_charge_mode_t *m, bool read_ok, bool vbus_good, uint32_t now_ms);

// The caller wrote the power-off (the write may have failed). Schedules the retry.
void slate_charge_mode_off_attempted(slate_charge_mode_t *m, uint32_t now_ms);

// What the charging screen says.
typedef enum {
    SLATE_CHARGE_STATE_CHARGING,    // "charging", the next segment blinks
    SLATE_CHARGE_STATE_CHARGED,     // 100 % and not charging: "charged", no blink
    SLATE_CHARGE_STATE_PLUGGED_IN,  // not charging, below 100 %: "plugged in", no blink
} slate_charge_state_t;

slate_charge_state_t slate_charge_state(int percent, bool charging);

#ifdef __cplusplus
}
#endif
