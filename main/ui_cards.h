// The cards the ring menu and the board open. Each is a ui_card_def_t (ui_card.h).
#pragma once

#include "ui_card.h"

extern const ui_card_def_t UI_CARD_DEF_RESET;       // ui_card_reset.c
extern const ui_card_def_t UI_CARD_DEF_GAME_SETUP;  // ui_card_setup.c
extern const ui_card_def_t UI_CARD_DEF_TIMER;       // ui_card_timer.c
extern const ui_card_def_t UI_CARD_DEF_SETTINGS;    // ui_card_settings.c
// Placeholders (ui_card_stubs.c) until the real cards exist.
// TODO(cards): History (13) and the player card (11): replace these.
extern const ui_card_def_t UI_CARD_DEF_HISTORY;
extern const ui_card_def_t UI_CARD_DEF_PLAYER;      // arg: (void *)(uintptr_t)seat
