// The card framework (SPEC section 7). A card is a full-screen page that faces
// the player who opened it. Cards live in a stack: the ring menu (or a parent
// card) pushes one, ui_back() / the header's back button pops it, and popping
// the last one returns to the ring menu if it was opened there, else the board.
//
// Writing a card:
//   1. Define a ui_card_def_t with a build function (and optionally tick and
//      destroy) and declare it in ui_cards.h.
//   2. build(card) fills card->screen. Use ui_card_column() for the standard
//      padded column, ui_card_header() for the back button row, then the
//      widgets below. Lay out for card->w x card->h and check card->portrait
//      (320 x 480, a 2P player's card) against landscape (480 x 320).
//      Everything is in the player's own frame; the facing is the display
//      rotation, so nothing is ever turned by hand.
//   3. Keep a card's state in file-scope statics (one instance of a card is
//      open at a time) and reset it in build. Free anything in destroy.
//   4. A card that opens another card calls ui_card_push_child (same facing);
//      one that is cancelled calls ui_card_pop, and one that finishes
//      calls ui_card_close_all (a child card: ui_card_pop).
//
// Facing: near seats use BOARD_LANDSCAPE_ROTATION, far seats the opposite
// landscape rotation; on the 2P board the near seat (P1, bottom) uses portrait 0
// and the far seat (P2, top) portrait 180. 1P is near. Nothing is ever drawn at 90
// degrees to a player.
//
// Call everything on the LVGL task, or while holding the LVGL lock.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "ui_theme.h"

typedef struct ui_card ui_card_ctx_t;

typedef struct {
    const char *name;                                       // for logs
    void (*build)(ui_card_ctx_t *card);                     // fill card->screen
    void (*tick)(ui_card_ctx_t *card, uint32_t now_ms);     // optional: about once a second, top card only
    void (*destroy)(ui_card_ctx_t *card);                   // optional: before its objects are deleted
} ui_card_def_t;

struct ui_card {
    const ui_card_def_t *def;
    lv_obj_t *screen;               // the card's own screen, background BG
    int32_t w, h;                   // card size in the player's frame: 480x320 or 320x480
    bool portrait;                  // true for a card facing a 2P player
    bool far;                       // opened by a far seat (display turned 180 from the near one)
    uint8_t opener;                 // 0-based seat that opened it
    bool from_ring;                 // opened from the ring menu: back returns there
    lv_display_rotation_t rotation; // the display rotation the card uses
    void *arg;                      // what the opener passed to push
};

// Open a card facing `opener` (a seat of the current board). Turns the display,
// builds the card on a new screen and shows it. The ring must be closed by the
// caller (ui_open_card does it). Returns NULL if nothing could be opened.
ui_card_ctx_t *ui_card_push(const ui_card_def_t *def, uint8_t opener, void *arg);
// Open a card on top of the top one, facing the same way (no turn).
ui_card_ctx_t *ui_card_push_child(const ui_card_def_t *def, void *arg);
// Close the top card. The last one returns to the board (rebuilt, with the
// board's own rotation), with the ring menu open if the card came from it. Returns false if no card is open.
bool ui_card_pop(void);
// Close every card and rebuild the board (use after changing the game).
void ui_card_close_all(void);
bool ui_card_is_open(void);
ui_card_ctx_t *ui_card_top(void);
// Once a second from ui.c: runs the top card's tick.
void ui_card_tick(uint32_t now_ms);
// Internal (ui.c): delete every card screen without touching the board.
void ui_card_discard_all(void);

// ---- Layout helpers ----

// The card's main column on card->screen: full size, padding 12 / 16 / 14 (14
// side padding in portrait), flex column with the given gap.
lv_obj_t *ui_card_column(ui_card_ctx_t *card, int32_t gap);
// A 44 px row: the back button (VIOLET chevron + title, 17 px) on the left. Put
// other header items in the returned row after it (it is space-between).
// Back pops this card.
lv_obj_t *ui_card_header(ui_card_ctx_t *card, lv_obj_t *parent, const char *title);

// A plain label that never takes touches. Fixed-width labels wrap.
lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color);
// A plain flex container (no style, not clickable). row: true for a row.
lv_obj_t *ui_flex(lv_obj_t *parent, bool row, int32_t gap);

// ---- Buttons (44 px or taller, SPEC: padding 12/16, gaps 12) ----

typedef enum {
    UI_BTN_SECONDARY,   // PANEL with a LINE_STRONG border
    UI_BTN_PRIMARY,     // VIOLET with VIOLET_INK text; also "selected" in a choice
} ui_btn_style_t;

// A button with a centered label. cb runs on a tap (LV_EVENT_CLICKED) with user
// as the event's user data. The caller sets size and flex grow.
lv_obj_t *ui_button(lv_obj_t *parent, const char *text, const lv_font_t *font, ui_btn_style_t style,
                    lv_event_cb_t cb, void *user);
void ui_button_set_style(lv_obj_t *btn, ui_btn_style_t style);
void ui_button_set_text(lv_obj_t *btn, const char *text);
// A disabled button is dimmed and takes no taps.
void ui_button_set_enabled(lv_obj_t *btn, bool enabled);

// ---- Selected tile: PANEL with 1 px LINE_STRONG; selected VIOLET_PRESSED with 2 px VIOLET ----

// A clickable flex column (centered, gap 8) for the caller's content.
lv_obj_t *ui_tile(lv_obj_t *parent, lv_event_cb_t cb, void *user);
void ui_tile_set_selected(lv_obj_t *tile, bool selected);

// ---- Stepper: [-] value [+] ----

typedef struct ui_stepper ui_stepper_t;
// dir is -1 for the minus button, +1 for plus.
typedef void (*ui_step_fn_t)(ui_stepper_t *stepper, int dir);
struct ui_stepper {
    lv_obj_t *root, *minus, *plus, *value, *unit;
    ui_step_fn_t cb;
    void *user;
};
typedef struct {
    const char *minus_text, *plus_text;
    int32_t btn_w, btn_h;
    const lv_font_t *btn_font;
    const lv_font_t *value_font;
    const char *unit;                // small MUTED text after the value ("min"), or NULL
    ui_step_fn_t cb;
    void *user;
} ui_stepper_cfg_t;
// root is a row, 100 % wide; the caller owns *stepper (keep it in a static).
void ui_stepper_create(ui_stepper_t *stepper, lv_obj_t *parent, const ui_stepper_cfg_t *cfg);
void ui_stepper_set_value(ui_stepper_t *stepper, const char *text);

// ---- Segmented choice: one button per option, the selected one primary ----

#define UI_SEGMENT_MAX 4
typedef struct ui_segment ui_segment_t;
typedef void (*ui_segment_fn_t)(ui_segment_t *segment, int index);
struct ui_segment {
    lv_obj_t *root;
    lv_obj_t *btn[UI_SEGMENT_MAX];
    int count, selected;
    ui_segment_fn_t cb;
    void *user;
};
// root is a row, 100 % wide, buttons share it equally. The caller owns *segment.
void ui_segment_create(ui_segment_t *segment, lv_obj_t *parent, const char *const *labels, int count,
                       const lv_font_t *font, int32_t height, int32_t gap, ui_segment_fn_t cb, void *user);
void ui_segment_select(ui_segment_t *segment, int index);

// ---- Aspect icons ----

// An aspect icon (SLATE_ICON_* / ASPECT_*) as an image that takes no touches.
// size_index is one of ASPECT_SIZE_* (images/aspect_icons.h). An icon that is
// out of range (SLATE_ICON_NONE) gives an empty, hidden image.
lv_obj_t *ui_aspect_icon(lv_obj_t *parent, uint8_t icon, uint8_t size_index);
// Show another icon in an image made by ui_aspect_icon (hides it for none).
void ui_aspect_icon_set(lv_obj_t *img, uint8_t icon, uint8_t size_index);

// Let children draw `px` pixels outside obj (selection rings): LVGL clips a
// child to its parent unless the parent has overflow_visible and an ext draw
// size, which this sets.
void ui_allow_overflow(lv_obj_t *obj, int32_t px);
