// Player profile: name, ordered aspect icon picks and colors, plus helpers for
// an on-screen keyboard name editor.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_NAME_MAX    16      // bytes, not counting the NUL
#define SLATE_ICON_COUNT  6
#define SLATE_ICON_NONE   0xFF
#define SLATE_ICON_PICKS  3       // most icons one player can pick
// Longest text slate_player_display_name writes, including the NUL.
#define SLATE_DISPLAY_NAME_MAX (SLATE_NAME_MAX + 1)

// Icon ids (the aspect icons in docs/design/icons/), in this order.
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
    // means "show the seat's default name" (Rey, Kylo Ren, Osha, Darth Sidious).
    char name[SLATE_NAME_MAX + 1];
    // Picks in the order they were made, packed at the front; unused slots are
    // SLATE_ICON_NONE. No icon appears twice.
    uint8_t icons[SLATE_ICON_PICKS];
    uint32_t bg;        // background, 0xRRGGBB
    uint32_t text;      // text color, 0xRRGGBB
} slate_player_t;

// "Vigilance" etc., or "" if icon is out of range (including SLATE_ICON_NONE).
const char *slate_icon_name(slate_icon_t icon);

// Default name of a seat (0-based): "Rey", "Kylo Ren", "Osha", "Darth Sidious". Seats
// beyond the fourth fall back to seat 0.
const char *slate_player_default_name(uint8_t index);

// Default profile for a seat: empty name (so the seat default shows), and
//   P1 vigilance, heroism; Blue background
//   P2 command, villainy; Green text on black
//   P3 cunning, heroism; Yellow text on black
//   P4 aggression, villainy; Red background
// Seats beyond the fourth fall back to seat 0.
void slate_player_default(slate_player_t *player, uint8_t index);

bool slate_player_char_valid(char c);

// Name editing. Append refuses a character that is not printable ASCII, a
// leading space, or a full name; it returns whether the name changed.
bool slate_player_name_append(slate_player_t *player, char c);
bool slate_player_name_backspace(slate_player_t *player);
void slate_player_name_clear(slate_player_t *player);
// Remove leading and trailing spaces (call when the editor is confirmed).
void slate_player_name_trim(slate_player_t *player);

// Text to show: the name, or the seat's default name if the name is empty
// (index is the seat, 0-based). Writes at most cap bytes including the NUL and
// returns the length, or 0 if cap is too small.
size_t slate_player_display_name(const slate_player_t *player, uint8_t index, char *buf, size_t cap);

// Player card icon tile pressed: if the icon is picked, remove it and shift
// the later picks forward; otherwise append it when fewer than
// SLATE_ICON_PICKS are picked. Returns true if the picks changed (false for a
// full set, or an icon out of range).
bool slate_player_icon_toggle(slate_player_t *player, uint8_t icon);

// Number of picked icons (0..SLATE_ICON_PICKS).
uint8_t slate_player_icon_count(const slate_player_t *player);

// 1-based pick order of icon (the badge number on its tile), or 0 if not picked.
uint8_t slate_player_icon_rank(const slate_player_t *player, uint8_t icon);

// Valid name (NUL-terminated within the field, printable, trimmed), packed
// icons without repeats, and colors within 0xRRGGBB.
bool slate_player_is_valid(const slate_player_t *player);

#ifdef __cplusplus
}
#endif
