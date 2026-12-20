// Rotation ambiguity of displayed numbers (6 vs 9 on a rotated panel).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// True if value, rotated 180 degrees, reads as a different valid number
// (so it needs a mark showing which way up it is). Digits 0 and 8 rotate to
// themselves, 6 and 9 to each other; any other digit (including 1, which isn't
// symmetric in our font) makes the rotation unreadable. A rotation with a
// leading zero (e.g. 60 -> "09") isn't a valid display, so it's unambiguous.
// Negative values return false.
bool slate_number_rotation_ambiguous(int32_t value);

// ---- The line under an ambiguous number (owner decision 2026-12-19) ----
//
// A rounded bar, SLATE_UNDERLINE_WIDTH_PCT of the text's width, in the number's
// color, under the digits as the player sees them. All values are pixels in the
// player's own frame (y down).
#define SLATE_UNDERLINE_WIDTH_PCT 70
#define SLATE_UNDERLINE_MIN_THICK 4   // the thinnest and the smallest gap used to squeeze it in
#define SLATE_UNDERLINE_MIN_GAP   3

// The thickness and the gap to the digits' ink for a damage font size:
// 236 px 7 / 4, 200 px 6 / 5, smaller 4 / 4.
void slate_underline_metrics(int16_t damage_px, int16_t *thick, int16_t *gap);

// The bar's width for a text this wide.
int16_t slate_underline_width(int16_t text_w);

// Where the bar goes. ink_bottom is the first row under the digits' ink and
// limit the first row the bar must not reach (the next thing below, less its
// clearance). The bar takes `gap` then `thick`; if they do not fit the gap
// shrinks to SLATE_UNDERLINE_MIN_GAP, then the thickness to
// SLATE_UNDERLINE_MIN_THICK. Returns false if even that does not fit (the bar
// is still placed, at the minimum). *top is the bar's top row.
bool slate_underline_place(int16_t ink_bottom, int16_t limit, int16_t thick, int16_t gap, int16_t *top,
                           int16_t *thick_out);

#ifdef __cplusplus
}
#endif
