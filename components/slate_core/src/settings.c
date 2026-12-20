#include "slate_settings.h"

#include <string.h>

#include "le.h"

static const uint8_t MAGIC[4] = { 'O', 'S', 'S', 'T' };
#define SLATE_TIMER_LEGACY_MAX_MINUTES 95
#define SETTINGS_VERSION    4
#define SETTINGS_VERSION_V3 3   // before facing_2p; still loads
#define SETTINGS_VERSION_V2 2   // before names_shown; still loads
#define HEADER_SIZE      5   // magic + version
#define CRC_SIZE         4
#define GLOBAL_BYTES_V2  7
#define GLOBAL_BYTES_V3  8   // version 3: names_shown after the 7 of version 2
#define GLOBAL_BYTES     9   // version 4: facing_2p after names_shown
#define PROFILE_BYTES    (SLATE_NAME_MAX + SLATE_ICON_PICKS + 6)  // name + icons + 2 RGB colors
#define ICONS_OFFSET     SLATE_NAME_MAX
#define BG_OFFSET        (ICONS_OFFSET + SLATE_ICON_PICKS)
#define TEXT_OFFSET      (BG_OFFSET + 3)
#define PRESET_BYTES     (1 + SLATE_MAX_PLAYERS * PROFILE_BYTES)
#define V4_SIZE          (HEADER_SIZE + GLOBAL_BYTES + SLATE_MAX_PLAYERS * PRESET_BYTES + CRC_SIZE)
#define V3_SIZE          (V4_SIZE - (GLOBAL_BYTES - GLOBAL_BYTES_V3))
#define V2_SIZE          (V4_SIZE - (GLOBAL_BYTES - GLOBAL_BYTES_V2))
#define MIN_ENCODED_SIZE (HEADER_SIZE + CRC_SIZE)

_Static_assert(V4_SIZE <= SLATE_SETTINGS_ENCODED_MAX, "SLATE_SETTINGS_ENCODED_MAX too small");

// What + and - step through (after Off), and the values an older firmware saved
// that are no longer choices: they load and work as saved; a step moves from them
// to the next choice in its direction.
static const uint8_t AUTO_OFF_CHOICES[] = { 5, 15, 30, 60, 90 };
#define AUTO_OFF_COUNT (sizeof(AUTO_OFF_CHOICES) / sizeof(AUTO_OFF_CHOICES[0]))
static const uint8_t AUTO_OFF_LEGACY[] = { 1, 2, 10, 20, 45 };
#define AUTO_OFF_LEGACY_COUNT (sizeof(AUTO_OFF_LEGACY) / sizeof(AUTO_OFF_LEGACY[0]))

void slate_preset_defaults(slate_preset_t *preset, uint8_t player_count)
{
    if (player_count < 1 || player_count > SLATE_MAX_PLAYERS) {
        return;
    }
    memset(preset, 0, sizeof(*preset));   // also clears padding, so structs compare bytewise
    preset->counting_mode = SLATE_COUNT_LEFT_RIGHT;
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        slate_player_default(&preset->players[i], i);
    }
}

bool slate_preset_is_valid(const slate_preset_t *preset)
{
    if (preset->counting_mode >= SLATE_COUNT_MODE_COUNT) {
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
    settings->brightness = SLATE_BRIGHTNESS_DEFAULT;
    settings->auto_off_enabled = true;
    settings->auto_off_minutes = SLATE_AUTO_OFF_DEFAULT_MINUTES;
    settings->battery_display = SLATE_BATTERY_DISPLAY_ICON_PERCENT;
    settings->timer_minutes = SLATE_TIMER_DEFAULT_MINUTES;
    settings->timer_enabled = true;
    settings->player_count = SLATE_MAX_PLAYERS;
    settings->names_shown = true;
    settings->facing_2p = SLATE_FACING_OPPOSITE;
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
    for (size_t i = 0; i < AUTO_OFF_LEGACY_COUNT; i++) {
        if (AUTO_OFF_LEGACY[i] == minutes) {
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
        && settings->facing_2p < SLATE_FACING_COUNT
        && settings->player_count >= 1 && settings->player_count <= SLATE_MAX_PLAYERS;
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

void slate_settings_step_auto_off(slate_settings_t *settings, int dir)
{
    if (dir == 0) {
        return;
    }
    if (!settings->auto_off_enabled) {   // Off: + turns on at the shortest, - at the longest
        settings->auto_off_enabled = true;
        settings->auto_off_minutes = dir > 0 ? AUTO_OFF_CHOICES[0] : AUTO_OFF_CHOICES[AUTO_OFF_COUNT - 1];
        return;
    }
    const uint8_t minutes = settings->auto_off_minutes;
    if (dir > 0) {
        for (size_t i = 0; i < AUTO_OFF_COUNT; i++) {
            if (AUTO_OFF_CHOICES[i] > minutes) {
                settings->auto_off_minutes = AUTO_OFF_CHOICES[i];
                return;
            }
        }
    } else {
        for (size_t i = AUTO_OFF_COUNT; i > 0; i--) {
            if (AUTO_OFF_CHOICES[i - 1] < minutes) {
                settings->auto_off_minutes = AUTO_OFF_CHOICES[i - 1];
                return;
            }
        }
    }
    settings->auto_off_enabled = false;   // past either end is Off (the minutes stay a valid choice)
}

const uint8_t SLATE_TIMER_QUICK[SLATE_TIMER_QUICK_COUNT] = { 55, 75 };

int slate_settings_timer_quick_index(uint8_t minutes)
{
    for (int i = 0; i < SLATE_TIMER_QUICK_COUNT; i++) {
        if (SLATE_TIMER_QUICK[i] == minutes) {
            return i;
        }
    }
    return -1;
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
    if (dir == 0) {
        return minutes;
    }
    const int next = minutes + (dir > 0 ? SLATE_TIMER_STEP_MINUTES : -SLATE_TIMER_STEP_MINUTES);
    if (next > SLATE_TIMER_MAX_MINUTES) {
        return SLATE_TIMER_MIN_MINUTES;   // + at the longest rolls over to the shortest
    }
    return (uint8_t)(next < SLATE_TIMER_MIN_MINUTES ? SLATE_TIMER_MAX_MINUTES : next);
}

uint8_t slate_settings_step_brightness(uint8_t percent, int dir)
{
    return (uint8_t)step_clamped(percent, dir, SLATE_BRIGHTNESS_STEP, SLATE_BRIGHTNESS_MIN,
                                 SLATE_BRIGHTNESS_MAX);
}

static void put_rgb(uint8_t *p, uint32_t rgb)
{
    p[0] = (uint8_t)(rgb >> 16);
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)rgb;
}

static uint32_t get_rgb(const uint8_t *p)
{
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}

size_t slate_settings_encode(const slate_settings_t *settings, uint8_t *buf, size_t cap)
{
    if (cap < V4_SIZE) {
        return 0;
    }
    memcpy(buf, MAGIC, sizeof(MAGIC));
    buf[4] = SETTINGS_VERSION;
    uint8_t *p = buf + HEADER_SIZE;
    *p++ = settings->brightness;
    *p++ = settings->auto_off_enabled ? 1 : 0;
    *p++ = settings->auto_off_minutes;
    *p++ = settings->battery_display;
    *p++ = settings->timer_minutes;
    *p++ = settings->timer_enabled ? 1 : 0;
    *p++ = settings->player_count;
    *p++ = settings->names_shown ? 1 : 0;
    *p++ = settings->facing_2p;
    for (int i = 0; i < SLATE_MAX_PLAYERS; i++) {
        const slate_preset_t *preset = &settings->presets[i];
        *p++ = preset->counting_mode;
        for (int j = 0; j < SLATE_MAX_PLAYERS; j++) {
            const slate_player_t *pl = &preset->players[j];
            memset(p, 0, SLATE_NAME_MAX);
            memcpy(p, pl->name, strnlen(pl->name, SLATE_NAME_MAX));
            memcpy(p + ICONS_OFFSET, pl->icons, SLATE_ICON_PICKS);
            put_rgb(p + BG_OFFSET, pl->bg);
            put_rgb(p + TEXT_OFFSET, pl->text);
            p += PROFILE_BYTES;
        }
    }
    slate_put_u32(p, slate_crc32(buf, V4_SIZE - CRC_SIZE));
    return V4_SIZE;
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
    memcpy(pl->icons, p + ICONS_OFFSET, SLATE_ICON_PICKS);
    pl->bg = get_rgb(p + BG_OFFSET);
    pl->text = get_rgb(p + TEXT_OFFSET);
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
    const uint8_t version = buf[4];
    if (version != SETTINGS_VERSION && version != SETTINGS_VERSION_V3 && version != SETTINGS_VERSION_V2) {
        return SLATE_STATE_ERR_VERSION;
    }
    const size_t want = version == SETTINGS_VERSION ? V4_SIZE : version == SETTINGS_VERSION_V3 ? V3_SIZE : V2_SIZE;
    if (len != want) {
        return SLATE_STATE_ERR_SIZE;
    }
    if (slate_get_u32(buf + len - CRC_SIZE) != slate_crc32(buf, len - CRC_SIZE)) {
        return SLATE_STATE_ERR_CRC;
    }

    // Fields added by later versions keep their defaults when decoding older data
    // (names_shown: on, facing_2p: opposite).
    slate_settings_t decoded;
    slate_settings_defaults(&decoded);
    const uint8_t *p = buf + HEADER_SIZE;
    if (p[1] > 1 || p[5] > 1 || (version != SETTINGS_VERSION_V2 && p[GLOBAL_BYTES_V2] > 1) ||
        (version == SETTINGS_VERSION && p[GLOBAL_BYTES_V3] >= SLATE_FACING_COUNT)) {
        return SLATE_STATE_ERR_INVALID;
    }
    decoded.brightness = p[0];
    decoded.auto_off_enabled = p[1] == 1;
    decoded.auto_off_minutes = p[2];
    decoded.battery_display = p[3];
    // The longest length used to be 95 minutes: a saved 95 loads as the new longest, 90.
    decoded.timer_minutes = p[4] == SLATE_TIMER_LEGACY_MAX_MINUTES ? SLATE_TIMER_MAX_MINUTES : p[4];
    decoded.timer_enabled = p[5] == 1;
    decoded.player_count = p[6];
    if (version == SETTINGS_VERSION_V2) {
        p += GLOBAL_BYTES_V2;   // version 2: names stay on
    } else {
        decoded.names_shown = p[GLOBAL_BYTES_V2] == 1;
        if (version == SETTINGS_VERSION) {
            decoded.facing_2p = p[GLOBAL_BYTES_V3];
            p += GLOBAL_BYTES;
        } else {
            p += GLOBAL_BYTES_V3;   // version 3: facing stays opposite
        }
    }
    for (int i = 0; i < SLATE_MAX_PLAYERS; i++) {
        slate_preset_t *preset = &decoded.presets[i];
        preset->counting_mode = p[0];
        p += 1;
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
