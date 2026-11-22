// Player colors: presets, the custom swatch grid and RGB565 helpers.
// Colors are 0xRRGGBB.
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_COLOR_BLACK 0x000000u
#define SLATE_COLOR_WHITE 0xFFFFFFu
// Text color the counter draws for the Default preset instead of white (BONE).
// The player card draws plain white; the UI decides which to use.
#define SLATE_COLOR_DEFAULT_TEXT_COUNTER 0xECEBF5u

typedef struct {
    const char *name;
    uint32_t background;
    uint32_t text;
} slate_color_preset_t;

// Index of each preset in SLATE_COLOR_PRESETS (the order of the color row on
// the player card, before the custom "+").
typedef enum {
    SLATE_PRESET_DEFAULT = 0,
    SLATE_PRESET_BLUE_BG,
    SLATE_PRESET_GREEN_BG,
    SLATE_PRESET_RED_BG,
    SLATE_PRESET_YELLOW_BG,
    SLATE_PRESET_BLUE_TEXT,
    SLATE_PRESET_GREEN_TEXT,
    SLATE_PRESET_RED_TEXT,
    SLATE_PRESET_YELLOW_TEXT,
} slate_preset_id_t;

// Default (black/white); Blue, Green, Red, Yellow backgrounds
// (#3B8FC9, #22A05A, #C8372D, #E0B43C; white text, black on Yellow); then
// black backgrounds with Blue, Green, Red, Yellow text
// (#4FA8E0, #3FC07A, #E5534B, #E8C04A).
#define SLATE_COLOR_PRESET_COUNT 9
extern const slate_color_preset_t SLATE_COLOR_PRESETS[SLATE_COLOR_PRESET_COUNT];

// Index of the preset with exactly this background and text, or -1 (custom).
int slate_color_find_preset(uint32_t background, uint32_t text);

// Text color the counter draws: SLATE_COLOR_DEFAULT_TEXT_COUNTER when the pair
// is the Default preset, otherwise `text` unchanged.
uint32_t slate_color_counter_text(uint32_t background, uint32_t text);

// Custom color swatches: a 9-column by 3-row grid, row-major as displayed
// (index = row * SLATE_COLOR_SWATCH_COLS + column). Column 0 is the neutrals
// (black, gray, white); columns 1-8 are red, orange, yellow, green, teal,
// blue, violet, pink in deep, mid and light rows.
#define SLATE_COLOR_SWATCH_COLS  9
#define SLATE_COLOR_SWATCH_ROWS  3
#define SLATE_COLOR_SWATCH_COUNT (SLATE_COLOR_SWATCH_COLS * SLATE_COLOR_SWATCH_ROWS)
extern const uint32_t SLATE_COLOR_SWATCHES[SLATE_COLOR_SWATCH_COUNT];

// 0xRRGGBB to RGB565 (truncating each channel to 5/6/5 bits).
uint16_t slate_color_to_rgb565(uint32_t rgb);

// The color the display actually shows: rgb through RGB565 and back, expanding
// each channel by bit replication (so white stays white).
uint32_t slate_color_snap565(uint32_t rgb);

// SLATE_COLOR_BLACK or SLATE_COLOR_WHITE, whichever has the higher contrast
// ratio with background (WCAG 2 relative luminance). Ties go to white.
uint32_t slate_color_readable_text(uint32_t background);

#ifdef __cplusplus
}
#endif
