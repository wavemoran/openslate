// Placeholder cards for the ring's History and Players sectors, so they go
// through the framework already. Each shows only the header (back works).
// TODO(cards): replace with the History card (13) and the player card (11) and
// delete this file.
#include <stdio.h>

#include "ui_card.h"
#include "ui_cards.h"

static void build_history(ui_card_ctx_t *card)
{
    lv_obj_t *col = ui_card_column(card, 12);
    ui_card_header(card, col, "History");
}

static void build_player(ui_card_ctx_t *card)
{
    char title[16];
    snprintf(title, sizeof(title), "Player %u", (unsigned)(uintptr_t)card->arg + 1);
    lv_obj_t *col = ui_card_column(card, 12);
    ui_card_header(card, col, title);
}

const ui_card_def_t UI_CARD_DEF_HISTORY = { .name = "history", .build = build_history };
const ui_card_def_t UI_CARD_DEF_PLAYER = { .name = "player", .build = build_player };
