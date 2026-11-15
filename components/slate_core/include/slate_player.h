// Player profile: name, icon and color, plus helpers for an on-screen
// keyboard name editor.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_NAME_MAX   12      // bytes, not counting the NUL
#define SLATE_ICON_COUNT 6
#define SLATE_ICON_NONE  0xFF
// Longest text slate_player_display_name writes, including the NUL.
#define SLATE_DISPLAY_NAME_MAX (SLATE_NAME_MAX + 1)

// Icon ids (the aspect icons in assets/icons/aspects/), in this order.
typedef enum {
    SLATE_ICON_VIGILANCE = 0,
    SLATE_ICON_COMMAND,
    SLATE_ICON_AGGRESSION,
    SLATE_ICON_CUNNING,
    SLATE_ICON_VILLAINY,
    SLATE_ICON_HEROISM,
} slate_icon_t;

typedef struct {
    // Printable ASCII (0x20-0x7E) only, no leading or trailing space. Empty
    // means "show the default name" ("P1".."P4").
    char name[SLATE_NAME_MAX + 1];
    uint8_t icon;       // slate_icon_t or SLATE_ICON_NONE
    uint32_t color;     // 0xRRGGBB
} slate_player_t;

// "Vigilance" etc., or "" if icon is out of range (including SLATE_ICON_NONE).
const char *slate_icon_name(slate_icon_t icon);

// Default profile for a seat: empty name, a distinct icon, a distinct color
// from the color presets. Seats beyond the first four fall back to seat 0.
void slate_player_default(slate_player_t *player, uint8_t index);

bool slate_player_char_valid(char c);

// Name editing. Append refuses a character that is not printable ASCII, a
// leading space, or a full name; it returns whether the name changed.
bool slate_player_name_append(slate_player_t *player, char c);
bool slate_player_name_backspace(slate_player_t *player);
void slate_player_name_clear(slate_player_t *player);
// Remove leading and trailing spaces (call when the editor is confirmed).
void slate_player_name_trim(slate_player_t *player);

// Text to show: the name, or "P1".."P4" if the name is empty (index is the
// seat, 0-based). Writes at most cap bytes including the NUL and returns the
// length, or 0 if cap is too small.
size_t slate_player_display_name(const slate_player_t *player, uint8_t index, char *buf, size_t cap);

// Valid name (NUL-terminated within the field, printable, trimmed), icon and
// color.
bool slate_player_is_valid(const slate_player_t *player);

#ifdef __cplusplus
}
#endif
