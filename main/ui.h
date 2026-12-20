// The counter UI: the board for 1-4 players with its hub, timer pill and menu
// button.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "slate_touch.h"

// Turns the display to one of the four rotations (LV_DISPLAY_ROTATION_0 and
// _180 are portrait, _90 and _270 landscape; BOARD_LANDSCAPE_ROTATION in
// orientation.h is the normal landscape). On the device this is
// display_set_rotation; the host renderer passes its own.
typedef void (*ui_rotate_fn_t)(lv_display_rotation_t rotation);

// Sets the backlight, 0-100 %. On the device this is display_set_brightness.
typedef void (*ui_brightness_fn_t)(int percent);
// Optional hook (the Settings card and the charging screen use it). Call before
// ui_start. Without it brightness changes only change the stored setting.
void ui_set_brightness_fn(ui_brightness_fn_t fn);

// The touch input devices, one per finger (id 0 and 1 of the touch controller).
#define UI_TOUCH_COUNT SLATE_TOUCH_FINGERS

// Optional, before ui_start: lets the charging screen (below) turn the display
// before the counter exists. fn is as for ui_start; current is the rotation the
// display has now. ui_start sets the callback again.
void ui_set_rotate_fn(ui_rotate_fn_t fn, lv_display_rotation_t current);

// Build the counter for the game's current player count and make it the active
// screen (the boot screen is deleted). Call after counter_init, on the LVGL
// task or under the LVGL lock.
// touch[i] is the device of finger i; all of them get the hold time. A press is
// followed per device, so two fingers act on their own.
void ui_start(lv_indev_t *const touch[UI_TOUCH_COUNT], ui_rotate_fn_t rotate);

// Tear the UI down (the opposite of ui_start): deletes the board and any card,
// ring or timer. Used by the host harness to simulate a power cycle; the
// device never calls it.
void ui_stop(void);

// Rebuild the board after the game, the player count or the settings changed.
void ui_rebuild(void);

// The hub (or the 1P menu button) was held. opener_player is the 0-based seat
// the press started in: the ring opens facing that seat (ui_ring.c).
void ui_open_ring(uint8_t opener_player);

// Back one step: pops the topmost card (the last one returns to the ring menu
// if it was opened there, else to the board), or closes the ring. Returns false if nothing is open. The power key's short
// press calls it (power.c).
bool ui_back(void);

// What the ring's sectors open.
typedef enum {
    UI_CARD_HISTORY,
    UI_CARD_TIMER,
    UI_CARD_GAME_SETUP,
    UI_CARD_SETTINGS,
    UI_CARD_PLAYERS,   // opens the opener's own player card (ui_open_player_card)
    UI_CARD_RESET,
} ui_card_t;

// Open a card facing the opener (ui_card.h): closes the ring first.
void ui_open_card(ui_card_t card, uint8_t opener_player);

// A name was held (or the ring's Players sector): open that seat's player card,
// facing that seat.
void ui_open_player_card(uint8_t player);

// Hold-to-power-off screen (SPEC card 17): call with the hold progress 0..1
// while the key is held (it appears on the first call and updates after), and
// ui_power_off_hide when the key is let go. Faces BOARD_POWER_EDGE_ROTATION.
void ui_power_off_show(float progress);
void ui_power_off_hide(void);

// Charging-while-off screen (SPEC card 18): 5 segments of 20 %, the next one
// blinks once a second while charging. The word under it is "charging", or
// (not in the design, see slate_charge_mode.h) "charged" at 100 % and "plugged
// in" when it is not charging below 100 %; those two do not blink. Works
// without the counter and the UI started. The first call dims the backlight to
// UI_CHARGING_BRIGHTNESS through the brightness hook, if one is set (the
// startup leaves it unset until the first frame is out and dims by hand).
// Call again to update. ui_charging_hide brings back the previous screen and
// rotation, and, if the UI is running, the brightness setting.
#define UI_CHARGING_BRIGHTNESS 10   // percent
void ui_charging_show(int percent, bool charging);
void ui_charging_hide(void);
