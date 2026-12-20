// OpenSlate palette and fonts (docs/design/SPEC.md section 2,
// docs/brand/README.md). LVGL draws in RGB565, so translucent tints are
// pre-blended solid colors over black: use these values, not opacity.
#pragma once

#include "lvgl.h"

#define UI_HEX_BONE   0xECEBF5
#define UI_HEX_VIOLET 0xA08CFF
#define UI_HEX_AMBER  0xFFB547

#define UI_COLOR_BG             lv_color_hex(0x000000)       // screen background
#define UI_COLOR_PANEL          lv_color_hex(0x171724)       // neutral button fill, list row fill
#define UI_COLOR_LINE           lv_color_hex(0x262636)       // row borders, idle tracks
#define UI_COLOR_LINE_STRONG    lv_color_hex(0x3A3A52)       // dividers, unselected borders
#define UI_COLOR_BONE           lv_color_hex(UI_HEX_BONE)    // primary text, the mark's outline
#define UI_COLOR_MUTED          lv_color_hex(0x9A98B3)       // secondary text
#define UI_COLOR_VIOLET         lv_color_hex(UI_HEX_VIOLET)  // the only action color
#define UI_COLOR_VIOLET_INK     lv_color_hex(0x0E0820)       // text on violet
#define UI_COLOR_VIOLET_LINE    lv_color_hex(0x605499)       // outlines of interactive pills
#define UI_COLOR_VIOLET_PRESSED lv_color_hex(0x13111F)       // pressed band, selected tile fill
// Amber means exactly two things: the seams between players and the running change.
#define UI_COLOR_AMBER          lv_color_hex(UI_HEX_AMBER)
#define UI_COLOR_OVERTIME       lv_color_hex(0xFF7A59)       // timer overtime
#define UI_COLOR_DIM_SEAM       lv_color_hex(0x3A2A10)       // seams on the board dimmed behind the ring menu
#define UI_COLOR_DIM_NUMBER     lv_color_hex(0x1B1B26)       // damage numbers dimmed behind the ring menu

// Atkinson Hyperlegible Next Bold, pre-rendered (tools/gen_fonts.sh).
// 200, 152 and 88: digits, + and U+2212. 64: digits, : + U+2212 %. The rest:
// printable ASCII plus U+2212, U+00B7 and U+2026 (no arrow glyph in the font).
LV_FONT_DECLARE(slate_font_236);   // damage, 1P
LV_FONT_DECLARE(slate_font_200);   // damage, 2P
LV_FONT_DECLARE(slate_font_88);    // damage, small frames
LV_FONT_DECLARE(slate_font_64);    // big card numbers (timer, charge)
LV_FONT_DECLARE(slate_font_28);    // running change, -/+ hints, card headings, the 1P name
LV_FONT_DECLARE(slate_font_22);    // the 2P name, the 1P name after 28 px
LV_FONT_DECLARE(slate_font_17);    // names, labels, buttons
LV_FONT_DECLARE(slate_font_13);    // secondary text
