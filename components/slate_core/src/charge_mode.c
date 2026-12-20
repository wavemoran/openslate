#include "slate_charge_mode.h"

bool slate_charge_mode_should_start(const slate_charge_start_t *in)
{
    return in->power_on_reset && in->pmic_ok && in->source_ok && in->battery_ok &&
           (in->source & SLATE_CHARGE_SRC_VBUS) != 0 && (in->source & SLATE_CHARGE_SRC_PWR_KEY) == 0 &&
           in->vbus_good && in->battery_present && in->percent >= 0 && in->percent <= 100;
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
