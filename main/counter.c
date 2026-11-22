#include "counter.h"

#include "slate_save_policy.h"

#define HISTORY_COMBINE_MS 1500
#define SAVE_IDLE_MS       2000
#define SAVE_MAX_DELAY_MS  15000

static slate_game_t s_game;
static slate_history_t s_history;
static slate_timer_t s_timer;
static slate_settings_t s_settings;
static slate_save_policy_t s_policy;
static bool s_dirty_game;
static bool s_dirty_history;
static bool s_dirty_timer;
static bool s_dirty_settings;

static uint32_t timer_duration_ms(void)
{
    return (uint32_t)s_settings.timer_minutes * 60000u;
}

static void note_change(bool game, bool history, bool timer, bool settings, uint32_t now_ms)
{
    s_dirty_game |= game;
    s_dirty_history |= history;
    s_dirty_timer |= timer;
    s_dirty_settings |= settings;
    slate_save_policy_note_change(&s_policy, now_ms);
}

void counter_init(void)
{
    slate_save_policy_init(&s_policy, SAVE_IDLE_MS, SAVE_MAX_DELAY_MS);

    // TODO(persistence): load the settings blob (slate_settings_decode) and
    // fall back to the defaults if it is missing or rejected.
    slate_settings_defaults(&s_settings);

    // TODO(persistence): load the game (slate_state_codec) and history
    // (slate_history_decode); they must match each other and the player count.
    slate_game_new(&s_game, s_settings.player_count);
    slate_history_init(&s_history, HISTORY_COMBINE_MS);

    // TODO(persistence): load the timer (slate_timer_decode; it comes back paused).
    slate_timer_init(&s_timer, timer_duration_ms());
}

const slate_game_t *counter_game(void)
{
    return &s_game;
}

const slate_player_t *counter_player(uint8_t seat)
{
    if (seat >= SLATE_MAX_PLAYERS) {
        seat = 0;
    }
    return &s_settings.presets[s_game.player_count - 1].players[seat];
}

slate_count_mode_t counter_counting_mode(void)
{
    return (slate_count_mode_t)s_settings.presets[s_game.player_count - 1].counting_mode;
}

bool counter_set_player(uint8_t seat, const slate_player_t *player, uint32_t now_ms)
{
    if (seat >= s_game.player_count || !slate_player_is_valid(player)) {
        return false;
    }
    s_settings.presets[s_game.player_count - 1].players[seat] = *player;
    note_change(false, false, false, true, now_ms);   // saved with the settings (TODO(persistence))
    return true;
}

int16_t counter_adjust(uint8_t player, int16_t delta, uint32_t now_ms)
{
    const int16_t applied = slate_game_adjust(&s_game, player, delta);
    if (applied != 0) {
        const uint32_t game_time_s = slate_timer_elapsed_ms(&s_timer, now_ms) / 1000u;
        slate_history_record(&s_history, player, applied, s_game.damage[player], now_ms, game_time_s);
        note_change(true, true, false, false, now_ms);
    }
    return applied;
}

void counter_new_game(uint8_t player_count, uint32_t now_ms)
{
    if (slate_game_new(&s_game, player_count)) {
        s_settings.player_count = player_count;
        slate_history_clear(&s_history);
        slate_timer_init(&s_timer, timer_duration_ms());
        note_change(true, true, true, true, now_ms);
    }
}

void counter_reset_game(uint32_t now_ms)
{
    counter_new_game(s_game.player_count, now_ms);
}

const slate_history_t *counter_history(void)
{
    return &s_history;
}

const slate_timer_t *counter_timer(void)
{
    return &s_timer;
}

void counter_timer_toggle(uint32_t now_ms)
{
    if (slate_timer_running(&s_timer)) {
        slate_timer_pause(&s_timer, now_ms);
    } else {
        slate_timer_start(&s_timer, now_ms);
    }
    note_change(false, false, true, false, now_ms);
}

void counter_timer_reset(uint32_t now_ms)
{
    slate_timer_reset(&s_timer);
    note_change(false, false, true, false, now_ms);
}

const slate_settings_t *counter_settings(void)
{
    return &s_settings;
}

bool counter_set_settings(const slate_settings_t *settings, uint32_t now_ms)
{
    if (!slate_settings_is_valid(settings)) {
        return false;
    }
    const bool duration_changed = settings->timer_minutes != s_settings.timer_minutes;
    s_settings = *settings;
    if (duration_changed) {
        slate_timer_set_duration(&s_timer, timer_duration_ms());
    }
    note_change(false, false, duration_changed, true, now_ms);
    return true;
}

void counter_set_timer_enabled(bool enabled, uint32_t now_ms)
{
    slate_settings_t settings = s_settings;
    settings.timer_enabled = enabled;
    counter_set_settings(&settings, now_ms);
    if (!enabled) {
        counter_timer_reset(now_ms);
    }
}

// Write whatever is unsaved.
static void save_dirty(uint32_t now_ms)
{
    (void)now_ms;
    // TODO(persistence): encode each dirty blob (slate_settings_encode,
    // slate_state_encode, slate_history_encode, slate_timer_encode(now_ms)) and
    // hand it to the storage module; keep a flag set if a write fails so the
    // next poll retries.
    s_dirty_game = false;
    s_dirty_history = false;
    s_dirty_timer = false;
    s_dirty_settings = false;
}

void counter_poll(uint32_t now_ms)
{
    if (slate_save_policy_due(&s_policy, now_ms)) {
        save_dirty(now_ms);
        slate_save_policy_mark_saved(&s_policy);
    }
    // TODO(persistence): while the timer runs, re-save it every ~30 s so a power
    // cut loses little.
}

bool counter_save_pending(void)
{
    return slate_save_policy_pending(&s_policy);
}

void counter_flush(uint32_t now_ms)
{
    save_dirty(now_ms);
    slate_save_policy_mark_saved(&s_policy);
}
