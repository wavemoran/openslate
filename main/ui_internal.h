// Shared between ui.c, ui_counter.c and ui_hub.c; not part of the public API.
// Call everything on the LVGL task, or while holding the LVGL lock.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "slate_layout.h"
#include "slate_settings.h"

#define UI_MINUS         "\xE2\x88\x92"   // U+2212, the minus sign in the 28 px font
#define UI_HOLD_MS       450              // how long a press must last to count as a hold
#define UI_HINT_SHOW_MS  1500             // how long a "Hold for ..." hint stays

// The display rotation now (set through the rotate callback), and turning it.
lv_display_rotation_t ui_rotation(void);
void ui_rotate(lv_display_rotation_t rotation);
// The board's layout for the current game (valid after ui_start).
const slate_layout_t *ui_board_layout(void);
// True between ui_start and ui_stop (the counter screen exists).
bool ui_is_started(void);
// Set the backlight through the hook (ui_set_brightness_fn); no-op without one.
void ui_apply_brightness(int percent);

// Fingers. Each touch device (ui_start) is one finger. Code that keeps press
// state in a static (the hub's hold, the ring's press) must follow the one
// finger that started the press and ignore the other until it lets go:
//   PRESSED:  if (!ui_owner_take(&owner)) return;   // the other finger holds it
//   others:   if (!ui_owner_is(&owner)) return;
//   RELEASED: ui_owner_release(&owner) if click events (SHORT_CLICKED, ...) follow
//             that must still count, else ui_owner_drop.
//   PRESS_LOST, build and destroy: ui_owner_drop(&owner).
// A finger that is dragged onto the object gets no PRESSED (LVGL), so it never
// owns the press.
typedef struct {
    lv_indev_t *indev;
    bool released;   // its RELEASED came: the click events after it still count, but it no longer blocks
} ui_owner_t;
bool ui_owner_take(ui_owner_t *owner);
bool ui_owner_is(const ui_owner_t *owner);
void ui_owner_release(ui_owner_t *owner);
void ui_owner_drop(ui_owner_t *owner);
// Objects are press-locked: a finger that went down on one stays on it even
// after a card or the ring took the screen, and its hold or click still fires.
// Handlers of long presses and clicks check that their object is still on the
// screen the player sees, so the second finger cannot open a second card.
bool ui_on_active_screen(lv_obj_t *obj);
// 0 or 1: the finger whose device LVGL is processing now (inside an event
// callback); -1 if it is none of the board's devices.
int ui_finger_index(void);

// Overlay screens (power-off, charging): a new empty screen in the given
// rotation, remembering the screen and rotation to come back to. ui_overlay_show
// loads it; ui_overlay_end restores the previous screen and rotation and
// deletes the overlay.
lv_obj_t *ui_overlay_new(lv_display_rotation_t rotation);
void ui_overlay_show(lv_obj_t *overlay);
void ui_overlay_end(lv_obj_t *overlay);

// Where the design (CSS line-height 1) puts a 64 px label's glyphs relative to this
// font's: apply as translate_y to a 64 px tall label.
#define UI_BIG_GLYPH_DROP 10

// A non-clickable, non-scrollable object with no style (bare rectangle).
lv_obj_t *ui_plain(lv_obj_t *parent);

// Where a hint sits relative to its anchor point.
typedef enum {
    UI_HINT_BELOW,   // the anchor is the middle of the hint's top edge
    UI_HINT_ABOVE,   // the middle of its bottom edge
    UI_HINT_LEFT,    // the middle of its right edge
} ui_hint_anchor_t;

// Show a short hint ("Hold for menu") in 13 px text, replacing the one shown
// now. It fades out after about UI_HINT_SHOW_MS. rotated draws it at 180
// degrees, for a player on the far side. bg fills behind the text.
void ui_hint_show(const char *text, int32_t anchor_x, int32_t anchor_y, ui_hint_anchor_t anchor,
                  bool rotated, lv_color_t bg, lv_color_t fg);

// Board: panels, seams, counting (ui_counter.c)
void ui_counter_build(lv_obj_t *screen, const slate_layout_t *layout);
void ui_counter_destroy(void);

// Dim mode (behind the ring menu): the board draws only black, the damage
// numbers in DIM_NUMBER and the seams in DIM_SEAM; panels, names, icons and
// hints are hidden. Turning it off shows the board again without a rebuild.
void ui_counter_set_dim(bool dim);

// Whether the line under a seat's damage number is showing (for the screenshot checks).
bool ui_counter_underline_shown(uint8_t seat);

// Ring menu (ui_ring.c). The ring is a child of the screen, above everything.
void ui_ring_open(lv_obj_t *screen, const slate_layout_t *layout, uint8_t opener);
void ui_ring_close(void);
bool ui_ring_is_open(void);
// Once a second: the timer value line. Only that label changes.
void ui_ring_tick(uint32_t now_ms);
// The screen is being replaced: forget the ring (its objects go with the screen).
void ui_ring_destroy(void);

// Hub, 1P timer pill and menu button, battery, hint (ui_hub.c). Built last, so
// they sit on top of the board.
void ui_hub_build(lv_obj_t *screen, const slate_layout_t *layout);
void ui_hub_destroy(void);
// Hide (dim) or show the hub, pill, menu button, battery and hint.
void ui_hub_set_dim(bool dim);
// Once a second: timer text, battery level.
void ui_hub_tick(uint32_t now_ms);

// ---- Text fitting (ui_text.c) ----

#define UI_NAME_SUFFIX_MAX 8      // the longest text kept whole after a name (" 99")
#define UI_BATTERY_GLYPH_W_1P 24  // the 1P battery: glyph width, gap to the percent
#define UI_BATTERY_GAP_1P     5

typedef struct {
    const lv_font_t *font;
    slate_name_size_t size;
    char text[SLATE_NAME_MAX + UI_NAME_SUFFIX_MAX + 4];   // room for the 3-byte ellipsis
} ui_name_text_t;

int32_t ui_text_width(const lv_font_t *font, const char *text);
// Width of the 1P battery for a display mode (the widest it gets, "100%"); 0 when off.
int32_t ui_battery_width_1p(uint8_t mode);
// The text and font for a size chosen by slate_layout_name_fit: the name plus
// suffix, and for SLATE_NAME_SIZE_13_CUT the name cut with an ellipsis so that
// it fits avail (keep_tail keeps the end of the name instead of the start).
// `big` and `mid` are the fonts of SLATE_NAME_SIZE_BIG and _MID (NULL when there is none).
void ui_name_render(ui_name_text_t *out, const char *name, const char *suffix, slate_name_size_t size,
                    const lv_font_t *big, const lv_font_t *mid, int32_t avail, bool keep_tail);
// Choose the size for a room avail wide (no placement rules) and render.
void ui_name_fit(ui_name_text_t *out, const char *name, const char *suffix, int32_t avail, bool keep_tail);
