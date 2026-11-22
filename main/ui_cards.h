// The cards the ring menu and the board open. Each is a ui_card_def_t (ui_card.h).
#pragma once

#include "ui_card.h"

extern const ui_card_def_t UI_CARD_DEF_RESET;       // ui_card_reset.c
extern const ui_card_def_t UI_CARD_DEF_GAME_SETUP;  // ui_card_setup.c
extern const ui_card_def_t UI_CARD_DEF_TIMER;       // ui_card_timer.c
extern const ui_card_def_t UI_CARD_DEF_SETTINGS;    // ui_card_settings.c
extern const ui_card_def_t UI_CARD_DEF_HISTORY;     // ui_card_history.c
extern const ui_card_def_t UI_CARD_DEF_PLAYER;      // ui_card_player.c; arg: (void *)(uintptr_t)seat
// Children of the player card; arg: its working slate_player_t * (valid while
// the player card is open).
extern const ui_card_def_t UI_CARD_DEF_KEYBOARD;      // ui_card_keyboard.c: edits the name
extern const ui_card_def_t UI_CARD_DEF_CUSTOM_COLOR;  // ui_card_color.c: edits bg and text

// A child card changed the player card's working copy: redraw the player card
// (name row, tiles, color ring). Call before popping back to it.
void ui_card_player_refresh(void);
