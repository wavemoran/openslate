#include "slate_save_policy.h"

void slate_save_policy_init(slate_save_policy_t *policy, uint32_t idle_ms, uint32_t max_delay_ms)
{
    *policy = (slate_save_policy_t) {
        .idle_ms = idle_ms,
        .max_delay_ms = max_delay_ms,
    };
}

void slate_save_policy_note_change(slate_save_policy_t *policy, uint32_t now_ms)
{
    if (!policy->pending) {
        policy->pending = true;
        policy->first_change_ms = now_ms;
    }
    policy->last_change_ms = now_ms;
}

bool slate_save_policy_due(const slate_save_policy_t *policy, uint32_t now_ms)
{
    if (!policy->pending) {
        return false;
    }
    // Unsigned subtraction keeps working across uint32_t wraparound.
    return now_ms - policy->last_change_ms >= policy->idle_ms ||
           now_ms - policy->first_change_ms >= policy->max_delay_ms;
}

bool slate_save_policy_pending(const slate_save_policy_t *policy)
{
    return policy->pending;
}

void slate_save_policy_mark_saved(slate_save_policy_t *policy)
{
    policy->pending = false;
}
