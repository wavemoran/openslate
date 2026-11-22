// The counter UI: the board for 1-4 players with its hub, timer pill and menu
// button. The ring menu and the player card are the next steps.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

// Turns the display to landscape (true) or portrait (false). On the device this
// is display_set_rotation; the host renderer passes its own.
typedef void (*ui_rotate_fn_t)(bool landscape);

// Build the counter for the game's current player count and make it the active
// screen (the boot screen is deleted). Call after counter_init, on the LVGL
// task or under the LVGL lock.
void ui_start(lv_indev_t *touch, ui_rotate_fn_t rotate);

// Rebuild the board after the game, the player count or the settings changed.
void ui_rebuild(void);

// The hub (or the 1P menu button) was held. opener_player is the 0-based seat
// the press started in: the ring opens facing that seat (ui_ring.c).
void ui_open_ring(uint8_t opener_player);

// Back one step: closes the topmost layer (the ring now; each card registers
// its own back later). Returns false if nothing is open. The power key's short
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

// Open a card facing the opener. Stub: the cards are a later step.
void ui_open_card(ui_card_t card, uint8_t opener_player);

// A name was held: open that player's card. Stub: the cards are a later step.
void ui_open_player_card(uint8_t player);
