#include "counter.h"

#include "esp_log.h"
#include "slate_save_policy.h"
#include "slate_state_codec.h"
#include "storage.h"

#define HISTORY_COMBINE_MS 1500
#define SAVE_IDLE_MS       2000
#define SAVE_MAX_DELAY_MS  15000
#define TIMER_RESAVE_MS    30000   // while the timer runs: a power cut loses at most this

#define KEY_SETTINGS "settings"
#define KEY_GAME     "game"
#define KEY_HISTORY  "history"
#define KEY_TIMER    "timer"

#if SLATE_HISTORY_ENCODED_MAX > STORAGE_BLOB_MAX
#error "storage blob too small for the history"
#endif

static const char *TAG = "counter";

typedef bool (*save_fn_t)(const char *key, const uint8_t *buf, size_t len);

static slate_game_t s_game;
static slate_history_t s_history;
static slate_timer_t s_timer;
static slate_settings_t s_settings;
static slate_save_policy_t s_policy;
static bool s_dirty_game;
static bool s_dirty_history;
static bool s_dirty_timer;
static bool s_dirty_settings;
static uint32_t s_timer_saved_ms;
// Scratch for loading and encoding. Only one caller at a time: counter_init
// runs before the UI, the rest on the LVGL task (or under its lock).
static uint8_t s_blob[STORAGE_BLOB_MAX];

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

// Load a blob into s_blob; returns its length, or 0 if it is missing.
static size_t load_blob(const char *key)
{
    size_t len = sizeof(s_blob);
    return storage_load(key, s_blob, &len) ? len : 0;
}

// A loaded history is only usable if every entry belongs to a seat of the game.
static bool history_fits(const slate_history_t *history, uint8_t player_count)
{
    for (uint16_t i = 0; i < slate_history_count(history); i++) {
        if (slate_history_get(history, i)->player >= player_count) {
            return false;
        }
    }
    return true;
}

void counter_init(void)
{
    slate_save_policy_init(&s_policy, SAVE_IDLE_MS, SAVE_MAX_DELAY_MS);
    s_dirty_game = s_dirty_history = s_dirty_timer = s_dirty_settings = false;
    s_timer_saved_ms = 0;

    // Settings: the defaults if missing or rejected (the decoder leaves them alone on error).
    slate_settings_defaults(&s_settings);
    size_t len = load_blob(KEY_SETTINGS);
    if (len) {
        const slate_state_result_t res = slate_settings_decode(s_blob, len, &s_settings);
        if (res != SLATE_STATE_OK) {
            ESP_LOGW(TAG, "saved settings rejected (code %d); using defaults", (int)res);
        }
    }

    // Game and history: both must load, agree with each other and with the
    // settings' player count, or the game starts fresh.
    bool game_ok = false;
    slate_game_t game;
    slate_history_t history;
    slate_history_init(&history, HISTORY_COMBINE_MS);
    len = load_blob(KEY_GAME);
    if (len) {
        const slate_state_result_t res = slate_state_decode(s_blob, len, &game);
        game_ok = res == SLATE_STATE_OK && game.player_count == s_settings.player_count;
        if (!game_ok) {
            ESP_LOGW(TAG, "saved game rejected (code %d); starting fresh", (int)res);
        }
    }
    if (game_ok) {
        len = load_blob(KEY_HISTORY);
        if (len) {
            const slate_state_result_t res = slate_history_decode(s_blob, len, &history, HISTORY_COMBINE_MS);
            if (res != SLATE_STATE_OK || !history_fits(&history, game.player_count)) {
                ESP_LOGW(TAG, "saved history rejected (code %d); starting empty", (int)res);
                slate_history_init(&history, HISTORY_COMBINE_MS);
            }
        }
        s_game = game;
    } else {
        slate_game_new(&s_game, s_settings.player_count);
    }
    s_history = history;

    // Timer: it comes back idle or paused. The settings' length wins over the saved one.
    slate_timer_init(&s_timer, timer_duration_ms());
    len = game_ok ? load_blob(KEY_TIMER) : 0;
    if (len) {
        slate_timer_t timer;
        const slate_state_result_t res = slate_timer_decode(s_blob, len, &timer);
        if (res == SLATE_STATE_OK) {
            s_timer = timer;
            slate_timer_set_duration(&s_timer, timer_duration_ms());
        } else {
            ESP_LOGW(TAG, "saved timer rejected (code %d); resetting", (int)res);
        }
    }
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
    note_change(false, false, false, true, now_ms);   // the presets are saved with the settings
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
        const bool count_changed = s_settings.player_count != player_count;
        s_settings.player_count = player_count;
        slate_history_clear(&s_history);
        slate_timer_init(&s_timer, timer_duration_ms());
        // Reset keeps the settings as they are; only a new count changes them.
        note_change(true, true, true, count_changed, now_ms);
    }
}

void counter_reset_game(uint32_t now_ms)
{
    // Damage and history only: the timer is left exactly as it is (the match goes on over several
    // games). The timer is marked changed so that it is saved with the zeros, as of now.
    if (slate_game_new(&s_game, s_game.player_count)) {
        slate_history_clear(&s_history);
        note_change(true, true, true, false, now_ms);
    }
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
        s_timer_saved_ms = now_ms;   // the first re-save is a full interval away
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

static bool save_blob(save_fn_t save, const char *key, size_t len)
{
    return len && save(key, s_blob, len);
}

static bool save_timer(save_fn_t save, uint32_t now_ms)
{
    if (!save_blob(save, KEY_TIMER, slate_timer_encode(&s_timer, now_ms, s_blob, sizeof(s_blob)))) {
        return false;
    }
    s_dirty_timer = false;
    s_timer_saved_ms = now_ms;
    return true;
}

// Write whatever is unsaved; true if all of it went. A blob that fails keeps
// its dirty flag, so the caller can try again.
static bool save_dirty(save_fn_t save, uint32_t now_ms)
{
    bool ok = true;
    if (s_dirty_settings) {
        if (save_blob(save, KEY_SETTINGS, slate_settings_encode(&s_settings, s_blob, sizeof(s_blob)))) {
            s_dirty_settings = false;
        } else {
            ok = false;
        }
    }
    if (s_dirty_game) {
        if (save_blob(save, KEY_GAME, slate_state_encode(&s_game, s_blob, sizeof(s_blob)))) {
            s_dirty_game = false;
        } else {
            ok = false;
        }
    }
    if (s_dirty_history) {
        if (save_blob(save, KEY_HISTORY, slate_history_encode(&s_history, s_blob, sizeof(s_blob)))) {
            s_dirty_history = false;
        } else {
            ok = false;
        }
    }
    if (s_dirty_timer && !save_timer(save, now_ms)) {
        ok = false;
    }
    return ok;
}

// The save only queues the blob for the storage task, so it can't fail here.
static bool save_queued(const char *key, const uint8_t *buf, size_t len)
{
    storage_save_async(key, buf, len);
    return true;
}

void counter_poll(uint32_t now_ms)
{
    if (slate_save_policy_due(&s_policy, now_ms)) {
        save_dirty(save_queued, now_ms);
        slate_save_policy_mark_saved(&s_policy);
    }
    if (slate_timer_running(&s_timer) && now_ms - s_timer_saved_ms >= TIMER_RESAVE_MS) {
        save_timer(save_queued, now_ms);
    }
}

bool counter_save_pending(void)
{
    return slate_save_policy_pending(&s_policy);
}

void counter_flush(uint32_t now_ms)
{
    bool ok = save_dirty(storage_save, now_ms);
    if (slate_timer_running(&s_timer) && !s_dirty_timer) {
        ok = save_timer(storage_save, now_ms) && ok;
    }
    if (ok) {
        slate_save_policy_mark_saved(&s_policy);
    }
}
