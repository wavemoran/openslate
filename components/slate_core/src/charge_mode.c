#include "slate_charge_mode.h"

static bool percent_valid(int percent)
{
    return percent >= 0 && percent <= 100;
}

slate_charge_start_decision_t slate_charge_mode_decide(const slate_charge_start_t *in)
{
    if (!in->pmic_ok || !in->battery_ok) {
        return SLATE_CHARGE_START_NORMAL;
    }
    if (in->restart_requested) {
        if (!in->vbus_good) {
            return SLATE_CHARGE_START_POWER_OFF;
        }
        return (in->battery_present && percent_valid(in->percent)) ? SLATE_CHARGE_START_CHARGING
                                                                  : SLATE_CHARGE_START_NORMAL;
    }
    const bool usb_started = in->source_ok && (in->source & SLATE_CHARGE_SRC_VBUS) != 0 &&
                             (in->source & SLATE_CHARGE_SRC_PWR_KEY) == 0;
    return (in->power_on_reset && usb_started && in->vbus_good && in->battery_present &&
            percent_valid(in->percent)) ? SLATE_CHARGE_START_CHARGING : SLATE_CHARGE_START_NORMAL;
}

bool slate_charge_mode_off_restarts(bool read_ok, bool vbus_good, bool battery_present, int percent)
{
    return read_ok && vbus_good && battery_present && percent_valid(percent);
}

void slate_charge_mode_init(slate_charge_mode_t *m)
{
    slate_power_key_config_t cfg;
    slate_power_key_config_defaults(&cfg);
    slate_power_key_init(&m->key, &cfg);
    m->unplugged_reads = 0;
    m->off_tried = false;
    m->retry_ms = 0;
}

slate_charge_event_t slate_charge_mode_key(slate_charge_mode_t *m, bool pressed, uint32_t now_ms)
{
    const bool was_down = m->key.state == SLATE_POWER_KEY_STATE_DOWN;
    (void)slate_power_key_feed(&m->key, pressed, now_ms);
    const bool is_down = m->key.state == SLATE_POWER_KEY_STATE_DOWN;
    return (!was_down && is_down) ? SLATE_CHARGE_EVENT_START : SLATE_CHARGE_EVENT_NONE;
}

slate_charge_event_t slate_charge_mode_vbus(slate_charge_mode_t *m, bool read_ok, bool vbus_good, uint32_t now_ms)
{
    if (read_ok && vbus_good) {
        const bool recovered = m->off_tried;
        m->unplugged_reads = 0;
        m->off_tried = false;
        return recovered ? SLATE_CHARGE_EVENT_START : SLATE_CHARGE_EVENT_NONE;
    }
    if (m->off_tried) {
        return (int32_t)(now_ms - m->retry_ms) >= 0 ? SLATE_CHARGE_EVENT_POWER_OFF : SLATE_CHARGE_EVENT_NONE;
    }
    if (!read_ok) {
        m->unplugged_reads = 0;   // doubt: not unplugged, and the run starts again
        return SLATE_CHARGE_EVENT_NONE;
    }
    if (m->unplugged_reads < SLATE_CHARGE_UNPLUGGED_READS) {
        m->unplugged_reads++;
    }
    return m->unplugged_reads >= SLATE_CHARGE_UNPLUGGED_READS ? SLATE_CHARGE_EVENT_POWER_OFF
                                                              : SLATE_CHARGE_EVENT_NONE;
}

void slate_charge_mode_off_attempted(slate_charge_mode_t *m, uint32_t now_ms)
{
    m->off_tried = true;
    m->retry_ms = now_ms + SLATE_CHARGE_OFF_RETRY_MS;
}

slate_charge_state_t slate_charge_state(int percent, bool charging)
{
    if (charging) {
        return SLATE_CHARGE_STATE_CHARGING;
    }
    return percent >= 100 ? SLATE_CHARGE_STATE_CHARGED : SLATE_CHARGE_STATE_PLUGGED_IN;
}
