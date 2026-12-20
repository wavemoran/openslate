#pragma once

#include "lvgl.h"
#include "ui_theme.h"

// OpenSlate brand colors (see docs/brand/README.md).
#define LOGO_COLOR_SLATE   UI_COLOR_BONE     // #ECEBF5
#define LOGO_COLOR_CHEVRON UI_COLOR_VIOLET   // #A08CFF
#define LOGO_COLOR_SEAM    UI_COLOR_AMBER    // #FFB547

// Sizes the UI uses (outer width of the mark in pixels).
#define LOGO_WIDTH_BOOT    172   // 3.125 px per grid unit: the 480x320 boot splash
#define LOGO_WIDTH_MENU    44    // hub, 1P menu button
#define LOGO_WIDTH_RING    32    // ring menu center
#define LOGO_WIDTH_HUB_BATTERY 28   // 3P/4P hub, timer off and battery on (21 px tall)
#define LOGO_WIDTH_SMALL   16

// Draw the OpenSlate mark (a slate, one chevron facing each side of the
// table and the amber seam between them) with LVGL primitives, no bitmap.
// `width` is the outer width of the slate in pixels; the height follows
// (41/55 of it). The stroke row is picked from the width (>= 64, >= 40, >= 24,
// smaller, see "Small sizes" in the brand README): strokes thicken as the mark
// shrinks and the seam is left out below 24 px. Returns a non-clickable
// container of that size, so it doesn't block touches beneath.
lv_obj_t *logo_create(lv_obj_t *parent, int32_t width);
