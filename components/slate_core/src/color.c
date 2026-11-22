#include "slate_color.h"

#include <math.h>

const slate_color_preset_t SLATE_COLOR_PRESETS[SLATE_COLOR_PRESET_COUNT] = {
    { "Default",     SLATE_COLOR_BLACK, SLATE_COLOR_WHITE },
    { "Blue",        0x3B8FC9u,         SLATE_COLOR_WHITE },
    { "Green",       0x22A05Au,         SLATE_COLOR_WHITE },
    { "Red",         0xC8372Du,         SLATE_COLOR_WHITE },
    { "Yellow",      0xE0B43Cu,         SLATE_COLOR_BLACK },
    { "Blue text",   SLATE_COLOR_BLACK, 0x4FA8E0u },
    { "Green text",  SLATE_COLOR_BLACK, 0x3FC07Au },
    { "Red text",    SLATE_COLOR_BLACK, 0xE5534Bu },
    { "Yellow text", SLATE_COLOR_BLACK, 0xE8C04Au },
};

// Copied from docs/design/html/16-custom-color.html.
const uint32_t SLATE_COLOR_SWATCHES[SLATE_COLOR_SWATCH_COUNT] = {
    0x000000, 0x831410, 0x834810, 0x836D10, 0x108539, 0x108583, 0x105083, 0x411483, 0x831452,
    0x5A5A6E, 0xCD2C29, 0xCD7529, 0xCDAA29, 0x29CA62, 0x29CAC5, 0x2981CD, 0x6A2CCD, 0xCD2C83,
    0xFFFFFF, 0xE6898B, 0xE6B68B, 0xE6D28B, 0x8BE6A4, 0x8BE6E6, 0x8BBAE6, 0xAC89E6, 0xE689BD,
};

int slate_color_find_preset(uint32_t background, uint32_t text)
{
    for (int i = 0; i < SLATE_COLOR_PRESET_COUNT; i++) {
        if (SLATE_COLOR_PRESETS[i].background == background && SLATE_COLOR_PRESETS[i].text == text) {
            return i;
        }
    }
    return -1;
}

uint32_t slate_color_counter_text(uint32_t background, uint32_t text)
{
    if (slate_color_find_preset(background, text) == SLATE_PRESET_DEFAULT) {
        return SLATE_COLOR_DEFAULT_TEXT_COUNTER;
    }
    return text;
}

uint16_t slate_color_to_rgb565(uint32_t rgb)
{
    return (uint16_t)(((rgb >> 8) & 0xF800u) | ((rgb >> 5) & 0x07E0u) | ((rgb >> 3) & 0x001Fu));
}

uint32_t slate_color_snap565(uint32_t rgb)
{
    const uint32_t v = slate_color_to_rgb565(rgb);
    const uint32_t r5 = v >> 11, g6 = (v >> 5) & 0x3Fu, b5 = v & 0x1Fu;
    const uint32_t r = (r5 << 3) | (r5 >> 2);
    const uint32_t g = (g6 << 2) | (g6 >> 4);
    const uint32_t b = (b5 << 3) | (b5 >> 2);
    return (r << 16) | (g << 8) | b;
}

// WCAG 2 linearization of one 8-bit sRGB channel.
static double linearize(uint32_t channel)
{
    double c = channel / 255.0;
    return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

uint32_t slate_color_readable_text(uint32_t background)
{
    double lum = 0.2126 * linearize((background >> 16) & 0xFF)
               + 0.7152 * linearize((background >> 8) & 0xFF)
               + 0.0722 * linearize(background & 0xFF);
    double white = 1.05 / (lum + 0.05);
    double black = (lum + 0.05) / 0.05;
    return black > white ? SLATE_COLOR_BLACK : SLATE_COLOR_WHITE;
}
