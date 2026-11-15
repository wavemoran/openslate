#include "slate_settings.h"

#include <stdlib.h>
#include <string.h>

#include "le.h"

static const uint8_t MAGIC[4] = { 'O', 'S', 'S', 'T' };
#define SETTINGS_VERSION 1
#define HEADER_SIZE      5   // magic + version
#define CRC_SIZE         4
#define GLOBAL_BYTES     8
#define PROFILE_BYTES    16  // name (12) + icon + RGB
#define PRESET_BYTES     (3 + SLATE_MAX_PLAYERS * PROFILE_BYTES)
#define V1_SIZE          (HEADER_SIZE + GLOBAL_BYTES + SLATE_MAX_PLAYERS * PRESET_BYTES + CRC_SIZE)
#define MIN_ENCODED_SIZE (HEADER_SIZE + CRC_SIZE)

_Static_assert(V1_SIZE <= SLATE_SETTINGS_ENCODED_MAX, "SLATE_SETTINGS_ENCODED_MAX too small");
_Static_assert(SLATE_NAME_MAX == 12, "profile layout assumes 12-byte names");

static const uint8_t AUTO_OFF_CHOICES[] = { 1, 2, 5, 10, 15, 20, 30, 45, 60 };
#define AUTO_OFF_COUNT (sizeof(AUTO_OFF_CHOICES) / sizeof(AUTO_OFF_CHOICES[0]))

void slate_preset_defaults(slate_preset_t *preset, uint8_t player_count)
{
    if (player_count < 1 || player_count > SLATE_MAX_PLAYERS) {
        return;
    }
    memset(preset, 0, sizeof(*preset));   // also clears padding, so structs compare bytewise
    preset->starting_life = player_count >= 3 ? 40 : SLATE_STARTING_LIFE_DEFAULT;
    preset->counting_mode = SLATE_COUNT_UP_DOWN;
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        slate_player_default(&preset->players[i], i);
    }
}

bool slate_preset_is_valid(const slate_preset_t *preset)
{
    if (preset->starting_life < SLATE_STARTING_LIFE_MIN ||
        preset->starting_life > SLATE_STARTING_LIFE_MAX ||
        preset->counting_mode >= SLATE_COUNT_MODE_COUNT) {
        return false;
    }
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        if (!slate_player_is_valid(&preset->players[i])) {
            return false;
        }
    }
    return true;
}

void slate_settings_defaults(slate_settings_t *settings)
{
    memset(settings, 0, sizeof(*settings));
    settings->auto_off_enabled = true;
    settings->auto_off_minutes = SLATE_AUTO_OFF_DEFAULT_MINUTES;
    settings->timer_minutes = SLATE_TIMER_DEFAULT_MINUTES;
    settings->timer_enabled = true;
    settings->battery_display = SLATE_BATTERY_DISPLAY_ICON;
    settings->brightness = SLATE_BRIGHTNESS_DEFAULT;
    settings->layout_3p = SLATE_LAYOUT_3P_TOP_SINGLE;
    settings->repeat_step = SLATE_REPEAT_STEP_DEFAULT;
    for (uint8_t n = 1; n <= SLATE_MAX_PLAYERS; n++) {
        slate_preset_defaults(&settings->presets[n - 1], n);
    }
}

static bool is_auto_off_choice(uint8_t minutes)
{
    for (size_t i = 0; i < AUTO_OFF_COUNT; i++) {
        if (AUTO_OFF_CHOICES[i] == minutes) {
            return true;
        }
    }
    return false;
}

bool slate_settings_is_valid(const slate_settings_t *settings)
{
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        if (!slate_preset_is_valid(&settings->presets[i])) {
            return false;
        }
    }
    return is_auto_off_choice(settings->auto_off_minutes)
        && settings->timer_minutes >= SLATE_TIMER_MIN_MINUTES
        && settings->timer_minutes <= SLATE_TIMER_MAX_MINUTES
        && settings->timer_minutes % SLATE_TIMER_STEP_MINUTES == 0
        && settings->battery_display <= SLATE_BATTERY_DISPLAY_ICON_PERCENT
        && settings->brightness >= SLATE_BRIGHTNESS_MIN
        && settings->brightness <= SLATE_BRIGHTNESS_MAX
        && settings->brightness % SLATE_BRIGHTNESS_STEP == 0
        && settings->layout_3p < SLATE_LAYOUT_3P_COUNT
        && (settings->repeat_step == SLATE_REPEAT_STEP_DEFAULT ||
            settings->repeat_step == SLATE_REPEAT_STEP_FAST);
}

slate_preset_t *slate_settings_preset(slate_settings_t *settings, uint8_t player_count)
{
    if (player_count < 1 || player_count > SLATE_MAX_PLAYERS) {
        return NULL;
    }
    return &settings->presets[player_count - 1];
}

bool slate_settings_reset_preset(slate_settings_t *settings, uint8_t player_count)
{
    slate_preset_t *preset = slate_settings_preset(settings, player_count);
    if (preset == NULL) {
        return false;
    }
    slate_preset_defaults(preset, player_count);
    return true;
}

uint8_t slate_settings_step_auto_off(uint8_t minutes, int dir)
{
    if (dir > 0) {
        for (size_t i = 0; i < AUTO_OFF_COUNT; i++) {
            if (AUTO_OFF_CHOICES[i] > minutes) {
                return AUTO_OFF_CHOICES[i];
            }
        }
        return AUTO_OFF_CHOICES[AUTO_OFF_COUNT - 1];
    }
    if (dir < 0) {
        for (size_t i = AUTO_OFF_COUNT; i > 0; i--) {
            if (AUTO_OFF_CHOICES[i - 1] < minutes) {
                return AUTO_OFF_CHOICES[i - 1];
            }
        }
        return AUTO_OFF_CHOICES[0];
    }
    uint8_t best = AUTO_OFF_CHOICES[0];
    int best_dist = abs((int)minutes - (int)best);
    for (size_t i = 1; i < AUTO_OFF_COUNT; i++) {
        int dist = abs((int)minutes - (int)AUTO_OFF_CHOICES[i]);
        if (dist < best_dist) {  // strict: ties keep the smaller choice
            best = AUTO_OFF_CHOICES[i];
            best_dist = dist;
        }
    }
    return best;
}

static int step_clamped(int value, int dir, int step, int lo, int hi)
{
    if (dir > 0) {
        value += step;
    } else if (dir < 0) {
        value -= step;
    }
    return value < lo ? lo : (value > hi ? hi : value);
}

uint8_t slate_settings_step_timer(uint8_t minutes, int dir)
{
    return (uint8_t)step_clamped(minutes, dir, SLATE_TIMER_STEP_MINUTES, SLATE_TIMER_MIN_MINUTES,
                                 SLATE_TIMER_MAX_MINUTES);
}

uint8_t slate_settings_step_brightness(uint8_t percent, int dir)
{
    return (uint8_t)step_clamped(percent, dir, SLATE_BRIGHTNESS_STEP, SLATE_BRIGHTNESS_MIN,
                                 SLATE_BRIGHTNESS_MAX);
}

int16_t slate_settings_step_starting_life(int16_t life, int dir)
{
    return (int16_t)step_clamped(life, dir, 1, SLATE_STARTING_LIFE_MIN, SLATE_STARTING_LIFE_MAX);
}

size_t slate_settings_encode(const slate_settings_t *settings, uint8_t *buf, size_t cap)
{
    if (cap < V1_SIZE) {
        return 0;
    }
    memcpy(buf, MAGIC, sizeof(MAGIC));
    buf[4] = SETTINGS_VERSION;
    uint8_t *p = buf + HEADER_SIZE;
    *p++ = settings->auto_off_enabled ? 1 : 0;
    *p++ = settings->auto_off_minutes;
    *p++ = settings->timer_minutes;
    *p++ = settings->timer_enabled ? 1 : 0;
    *p++ = settings->battery_display;
    *p++ = settings->brightness;
    *p++ = settings->layout_3p;
    *p++ = settings->repeat_step;
    for (int i = 0; i < SLATE_MAX_PLAYERS; i++) {
        const slate_preset_t *preset = &settings->presets[i];
        slate_put_u16(p, (uint16_t)preset->starting_life);
        p[2] = preset->counting_mode;
        p += 3;
        for (int j = 0; j < SLATE_MAX_PLAYERS; j++) {
            const slate_player_t *pl = &preset->players[j];
            memset(p, 0, SLATE_NAME_MAX);
            memcpy(p, pl->name, strnlen(pl->name, SLATE_NAME_MAX));
            p[12] = pl->icon;
            p[13] = (uint8_t)(pl->color >> 16);
            p[14] = (uint8_t)(pl->color >> 8);
            p[15] = (uint8_t)pl->color;
            p += PROFILE_BYTES;
        }
    }
    slate_put_u32(p, slate_crc32(buf, V1_SIZE - CRC_SIZE));
    return V1_SIZE;
}

// Parse a stored profile; false if the name is not NUL-padded cleanly.
static bool decode_profile(const uint8_t *p, slate_player_t *pl)
{
    memset(pl, 0, sizeof(*pl));
    size_t len = 0;
    while (len < SLATE_NAME_MAX && p[len] != 0) {
        len++;
    }
    for (size_t i = len; i < SLATE_NAME_MAX; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    memcpy(pl->name, p, len);
    pl->icon = p[12];
    pl->color = ((uint32_t)p[13] << 16) | ((uint32_t)p[14] << 8) | p[15];
    return true;
}

slate_state_result_t slate_settings_decode(const uint8_t *buf, size_t len, slate_settings_t *settings)
{
    if (len < MIN_ENCODED_SIZE) {
        return SLATE_STATE_ERR_SIZE;
    }
    if (memcmp(buf, MAGIC, sizeof(MAGIC)) != 0) {
        return SLATE_STATE_ERR_MAGIC;
    }
    if (buf[4] != SETTINGS_VERSION) {
        return SLATE_STATE_ERR_VERSION;
    }
    if (len != V1_SIZE) {
        return SLATE_STATE_ERR_SIZE;
    }
    if (slate_get_u32(buf + len - CRC_SIZE) != slate_crc32(buf, len - CRC_SIZE)) {
        return SLATE_STATE_ERR_CRC;
    }

    // Fields added by later versions keep their defaults when decoding older data.
    slate_settings_t decoded;
    slate_settings_defaults(&decoded);
    const uint8_t *p = buf + HEADER_SIZE;
    if (p[0] > 1 || p[3] > 1) {
        return SLATE_STATE_ERR_INVALID;
    }
    decoded.auto_off_enabled = p[0] == 1;
    decoded.auto_off_minutes = p[1];
    decoded.timer_minutes = p[2];
    decoded.timer_enabled = p[3] == 1;
    decoded.battery_display = p[4];
    decoded.brightness = p[5];
    decoded.layout_3p = p[6];
    decoded.repeat_step = p[7];
    p += GLOBAL_BYTES;
    for (int i = 0; i < SLATE_MAX_PLAYERS; i++) {
        slate_preset_t *preset = &decoded.presets[i];
        preset->starting_life = (int16_t)slate_get_u16(p);
        preset->counting_mode = p[2];
        p += 3;
        for (int j = 0; j < SLATE_MAX_PLAYERS; j++) {
            if (!decode_profile(p, &preset->players[j])) {
                return SLATE_STATE_ERR_INVALID;
            }
            p += PROFILE_BYTES;
        }
    }
    if (!slate_settings_is_valid(&decoded)) {
        return SLATE_STATE_ERR_INVALID;
    }
    *settings = decoded;
    return SLATE_STATE_OK;
}
