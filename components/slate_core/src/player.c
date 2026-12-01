#include "slate_player.h"

#include <string.h>

#include "slate_color.h"
#include "slate_game.h"

static const char *const ICON_NAMES[SLATE_ICON_COUNT] = {
    "Vigilance", "Command", "Aggression", "Cunning", "Villainy", "Heroism",
};

static const char *const DEFAULT_NAMES[SLATE_MAX_PLAYERS] = { "Rey", "Kylo Ren", "Osha", "Darth Sidious" };

static const uint8_t DEFAULT_ICONS[SLATE_MAX_PLAYERS][SLATE_ICON_PICKS] = {
    { SLATE_ICON_VIGILANCE, SLATE_ICON_HEROISM, SLATE_ICON_NONE },       // Rey
    { SLATE_ICON_COMMAND, SLATE_ICON_VILLAINY, SLATE_ICON_NONE },        // Kylo Ren
    { SLATE_ICON_CUNNING, SLATE_ICON_HEROISM, SLATE_ICON_NONE },         // Osha
    { SLATE_ICON_AGGRESSION, SLATE_ICON_VILLAINY, SLATE_ICON_NONE },     // Darth Sidious
};

static const uint8_t DEFAULT_PRESET[SLATE_MAX_PLAYERS] = {
    SLATE_PRESET_BLUE_BG, SLATE_PRESET_GREEN_TEXT, SLATE_PRESET_YELLOW_TEXT, SLATE_PRESET_RED_BG,
};

const char *slate_icon_name(slate_icon_t icon)
{
    if ((unsigned)icon >= SLATE_ICON_COUNT) {
        return "";
    }
    return ICON_NAMES[icon];
}

const char *slate_player_default_name(uint8_t index)
{
    return DEFAULT_NAMES[index < SLATE_MAX_PLAYERS ? index : 0];
}

void slate_player_default(slate_player_t *player, uint8_t index)
{
    if (index >= SLATE_MAX_PLAYERS) {
        index = 0;
    }
    memset(player, 0, sizeof(*player));
    memcpy(player->icons, DEFAULT_ICONS[index], sizeof(player->icons));
    player->bg = SLATE_COLOR_PRESETS[DEFAULT_PRESET[index]].background;
    player->text = SLATE_COLOR_PRESETS[DEFAULT_PRESET[index]].text;
}

bool slate_player_char_valid(char c)
{
    return c >= 0x20 && c <= 0x7E;
}

bool slate_player_name_append(slate_player_t *player, char c)
{
    const size_t len = strlen(player->name);
    if (!slate_player_char_valid(c) || len >= SLATE_NAME_MAX || (c == ' ' && len == 0)) {
        return false;
    }
    player->name[len] = c;
    player->name[len + 1] = '\0';
    return true;
}

bool slate_player_name_backspace(slate_player_t *player)
{
    const size_t len = strlen(player->name);
    if (len == 0) {
        return false;
    }
    player->name[len - 1] = '\0';
    return true;
}

void slate_player_name_clear(slate_player_t *player)
{
    memset(player->name, 0, sizeof(player->name));
}

void slate_player_name_trim(slate_player_t *player)
{
    size_t len = strlen(player->name);
    while (len > 0 && player->name[len - 1] == ' ') {
        len--;
    }
    size_t lead = 0;
    while (lead < len && player->name[lead] == ' ') {
        lead++;
    }
    memmove(player->name, player->name + lead, len - lead);
    memset(player->name + (len - lead), 0, sizeof(player->name) - (len - lead));
}

size_t slate_player_display_name(const slate_player_t *player, uint8_t index, char *buf, size_t cap)
{
    if (player->name[0] != '\0') {
        const size_t len = strnlen(player->name, SLATE_NAME_MAX);
        if (cap < len + 1) {
            return 0;
        }
        memcpy(buf, player->name, len);
        buf[len] = '\0';
        return len;
    }
    const char *name = slate_player_default_name(index);
    const size_t len = strlen(name);
    if (cap < len + 1) {
        return 0;
    }
    memcpy(buf, name, len + 1);
    return len;
}

uint8_t slate_player_icon_count(const slate_player_t *player)
{
    uint8_t n = 0;
    while (n < SLATE_ICON_PICKS && player->icons[n] != SLATE_ICON_NONE) {
        n++;
    }
    return n;
}

uint8_t slate_player_icon_rank(const slate_player_t *player, uint8_t icon)
{
    const uint8_t n = slate_player_icon_count(player);
    for (uint8_t i = 0; i < n; i++) {
        if (player->icons[i] == icon) {
            return (uint8_t)(i + 1);
        }
    }
    return 0;
}

bool slate_player_icon_toggle(slate_player_t *player, uint8_t icon)
{
    if (icon >= SLATE_ICON_COUNT) {
        return false;
    }
    const uint8_t n = slate_player_icon_count(player);
    const uint8_t rank = slate_player_icon_rank(player, icon);
    if (rank > 0) {
        for (uint8_t i = (uint8_t)(rank - 1); i + 1 < SLATE_ICON_PICKS; i++) {
            player->icons[i] = player->icons[i + 1];
        }
        player->icons[SLATE_ICON_PICKS - 1] = SLATE_ICON_NONE;
        return true;
    }
    if (n >= SLATE_ICON_PICKS) {
        return false;
    }
    player->icons[n] = icon;
    return true;
}

bool slate_player_is_valid(const slate_player_t *player)
{
    size_t len = 0;
    while (len <= SLATE_NAME_MAX && player->name[len] != '\0') {
        if (!slate_player_char_valid(player->name[len])) {
            return false;
        }
        len++;
    }
    if (len > SLATE_NAME_MAX) {
        return false;
    }
    if (len > 0 && (player->name[0] == ' ' || player->name[len - 1] == ' ')) {
        return false;
    }
    // Icons: valid ids, packed at the front, no repeats.
    bool ended = false;
    for (uint8_t i = 0; i < SLATE_ICON_PICKS; i++) {
        const uint8_t icon = player->icons[i];
        if (icon == SLATE_ICON_NONE) {
            ended = true;
        } else if (ended || icon >= SLATE_ICON_COUNT) {
            return false;
        }
        for (uint8_t j = 0; j < i; j++) {
            if (icon != SLATE_ICON_NONE && player->icons[j] == icon) {
                return false;
            }
        }
    }
    return player->bg <= 0xFFFFFFu && player->text <= 0xFFFFFFu;
}
