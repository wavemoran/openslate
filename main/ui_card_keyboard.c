// Name keyboard (SPEC section 7, card 15): a child of the player card. QWERTY
// keys on a 20-column half-key grid. The card edits its own copy of the name;
// Done trims it and hands it to the player card, back throws it away.
//
// The two layouts (letters, and digits / punctuation) share one set of 33 key
// objects with the same geometry: a key's label and meaning change, nothing is
// created or deleted when "123" / "ABC" is pressed.
#include <stdio.h>
#include <string.h>

#include "slate_player.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

#define KEY_H    52
#define KEY_GAP  2
#define COLS     20
#define KEY_COUNT 33

typedef enum { K_CHAR, K_SHIFT, K_DELETE, K_MODE, K_SPACE } kind_t;

typedef struct {
    uint8_t col, span, row;
} slot_t;

typedef struct {
    kind_t kind;
    char ch;
    const char *label;   // for the non-character keys
} key_def_t;

typedef struct {
    lv_obj_t *obj;
    lv_obj_t *label;
    lv_obj_t *glyph[3];   // the delete key's drawing
} key_t;

static struct {
    slate_player_t *target;     // the player card's working copy
    slate_player_t edit;        // our copy (only the name is edited)
    uint8_t seat;
    bool symbols;               // the 123 layout
    bool shift;                 // the next letter is a capital
    key_t key[KEY_COUNT];
    key_def_t def[KEY_COUNT];
    lv_obj_t *field, *name, *caret, *hint, *count;
    lv_obj_t *shift_key;
} s;

// ---- Layout ----

// Slots, row by row: 10 / 9 (offset one column) / left key + 7 + delete / mode,
// space and 3 characters.
static const char *const LETTERS[4] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM", "-.'" };
// The 123 page (owner decision 2026-12-19): digits and punctuation in the same grid.
static const char *const SYMBOLS[4] = { "1234567890", "/:;()$&@\"", ",?!%+*=", "-.'" };

static slot_t slot_of(int i)
{
    if (i < 10) {
        return (slot_t){ (uint8_t)(i * 2), 2, 0 };
    }
    if (i < 19) {
        return (slot_t){ (uint8_t)(1 + (i - 10) * 2), 2, 1 };
    }
    if (i == 19) {
        return (slot_t){ 0, 3, 2 };
    }
    if (i < 27) {
        return (slot_t){ (uint8_t)(3 + (i - 20) * 2), 2, 2 };
    }
    if (i == 27) {
        return (slot_t){ 17, 3, 2 };
    }
    if (i == 28) {
        return (slot_t){ 0, 4, 3 };
    }
    if (i == 29) {
        return (slot_t){ 4, 10, 3 };
    }
    return (slot_t){ (uint8_t)(14 + (i - 30) * 2), 2, 3 };
}

// The meaning of every slot in the current layout.
static void define_keys(void)
{
    const char *const *rows = s.symbols ? SYMBOLS : LETTERS;
    int i = 0;
    for (const char *c = rows[0]; *c; c++) {
        s.def[i++] = (key_def_t){ K_CHAR, *c, NULL };
    }
    for (const char *c = rows[1]; *c; c++) {
        s.def[i++] = (key_def_t){ K_CHAR, *c, NULL };
    }
    s.def[i++] = s.symbols ? (key_def_t){ K_CHAR, '#', NULL } : (key_def_t){ K_SHIFT, 0, "Shift" };
    for (const char *c = rows[2]; *c; c++) {
        s.def[i++] = (key_def_t){ K_CHAR, *c, NULL };
    }
    s.def[i++] = (key_def_t){ K_DELETE, 0, NULL };
    s.def[i++] = (key_def_t){ K_MODE, 0, s.symbols ? "ABC" : "123" };
    s.def[i++] = (key_def_t){ K_SPACE, ' ', "Space" };
    for (const char *c = rows[3]; *c; c++) {
        s.def[i++] = (key_def_t){ K_CHAR, *c, NULL };
    }
}

static void style_key(int i)
{
    key_t *k = &s.key[i];
    const bool active = s.def[i].kind == K_SHIFT && s.shift;   // Shift is lit while a capital is due
    lv_obj_set_style_bg_color(k->obj, active ? UI_COLOR_VIOLET : UI_COLOR_PANEL, 0);
    lv_obj_set_style_border_width(k->obj, active ? 0 : 1, 0);
    lv_obj_set_style_text_color(k->obj, active ? UI_COLOR_VIOLET_INK : UI_COLOR_BONE, 0);
    lv_obj_set_style_text_color(k->label, active ? UI_COLOR_VIOLET_INK : UI_COLOR_BONE, 0);
}

static void show_keys(void)
{
    define_keys();
    for (int i = 0; i < KEY_COUNT; i++) {
        key_t *k = &s.key[i];
        const key_def_t *d = &s.def[i];
        const bool glyph = d->kind == K_DELETE;
        for (int g = 0; g < 3; g++) {
            lv_obj_set_hidden(k->glyph[g], !glyph);
        }
        lv_obj_set_hidden(k->label, glyph);
        if (!glyph) {
            char text[2] = { d->ch, 0 };
            lv_label_set_text(k->label, d->label ? d->label : text);
            lv_obj_set_style_text_font(k->label, d->label ? &slate_font_13 : &slate_font_17, 0);
        }
        style_key(i);
    }
}

// ---- The name field ----

static void show_name(void)
{
    const bool empty = s.edit.name[0] == 0;
    // The field's room: its width less the padding, the caret and the count at
    // the right. A name that does not fit shows its end (where the caret is):
    // 17 px, 13 px, then cut at the start with an ellipsis.
    lv_obj_update_layout(s.field);
    const int32_t avail = lv_obj_get_width(s.field) - 24 - 2 - 2 - ui_text_width(&slate_font_13, "16/16") - 8;
    ui_name_text_t fitted;
    ui_name_fit(&fitted, s.edit.name, "", avail, true);
    lv_obj_set_style_text_font(s.name, fitted.font, 0);
    lv_label_set_text(s.name, fitted.text);
    // Empty: the seat's default name shows in MUTED after the caret.
    char dflt[SLATE_DISPLAY_NAME_MAX];
    slate_player_display_name(&s.edit, s.seat, dflt, sizeof(dflt));
    lv_label_set_text(s.hint, empty ? dflt : "");
    lv_obj_set_hidden(s.hint, !empty);
    lv_label_set_text_fmt(s.count, "%u/%u", (unsigned)strlen(s.edit.name), SLATE_NAME_MAX);
}

// ---- Events ----

static void key_cb(lv_event_t *e)
{
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    const key_def_t *d = &s.def[i];
    switch (d->kind) {
    case K_CHAR:
    case K_SPACE: {
        char c = d->ch;
        if (c >= 'A' && c <= 'Z' && !s.shift) {
            c = (char)(c - 'A' + 'a');
        }
        if (slate_player_name_append(&s.edit, c) && s.shift) {
            s.shift = false;
            style_key(19);
        }
        break;
    }
    case K_SHIFT:
        s.shift = !s.shift;
        style_key(19);
        break;
    case K_DELETE:
        slate_player_name_backspace(&s.edit);
        if (s.edit.name[0] == 0 && !s.symbols) {   // an empty name starts with a capital again
            s.shift = true;
            style_key(19);
        }
        break;
    case K_MODE:
        s.symbols = !s.symbols;
        show_keys();
        break;
    }
    show_name();
}

static void done_cb(lv_event_t *e)
{
    (void)e;
    slate_player_name_trim(&s.edit);
    memcpy(s.target->name, s.edit.name, sizeof(s.target->name));
    ui_card_player_refresh();
    ui_card_pop();
}

static void back_cb(lv_event_t *e)
{
    (void)e;
    ui_card_pop();   // cancel: the player card keeps its name
}

// ---- Build ----

static const lv_point_precise_t CHEVRON[] = { { 10, 2 }, { 3, 9 }, { 10, 16 } };
// The delete key's drawing (22 x 16): a tag pointing left, and an x in it.
static const lv_point_precise_t TAG[] = { { 7, 1 }, { 21, 1 }, { 21, 15 }, { 7, 15 }, { 1, 8 }, { 7, 1 } };
static const lv_point_precise_t CROSS_A[] = { { 11, 5 }, { 17, 11 } };
static const lv_point_precise_t CROSS_B[] = { { 17, 5 }, { 11, 11 } };

static lv_obj_t *draw_line(lv_obj_t *parent, const lv_point_precise_t *pts, uint32_t n)
{
    lv_obj_t *line = lv_line_create(parent);
    lv_obj_remove_style_all(line);
    lv_obj_set_clickable(line, false);
    lv_obj_set_size(line, 22, 16);
    lv_line_set_points(line, pts, n);
    lv_obj_set_style_line_width(line, 2, 0);
    lv_obj_set_style_line_color(line, UI_COLOR_BONE, 0);
    lv_obj_center(line);
    return line;
}

static void make_key(lv_obj_t *kb, int i, int32_t x, int32_t w, int32_t y)
{
    key_t *k = &s.key[i];
    lv_obj_t *obj = ui_plain(kb);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, KEY_H);
    lv_obj_set_clickable(obj, true);
    lv_obj_set_style_radius(obj, 3, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, UI_COLOR_LINE_STRONG, 0);
    lv_obj_set_style_bg_color(obj, UI_COLOR_VIOLET_PRESSED, LV_STATE_PRESSED);
    lv_obj_add_event_cb(obj, key_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    k->obj = obj;
    k->label = ui_label(obj, "", &slate_font_17, UI_COLOR_BONE);
    lv_obj_center(k->label);
    k->glyph[0] = draw_line(obj, TAG, 6);
    k->glyph[1] = draw_line(obj, CROSS_A, 2);
    k->glyph[2] = draw_line(obj, CROSS_B, 2);
}

static void build(ui_card_ctx_t *card)
{
    memset(&s, 0, sizeof(s));
    s.target = card->arg;
    s.edit = *s.target;
    s.seat = card->opener;
    s.shift = s.edit.name[0] == 0;   // a capital to start a name

    const int32_t pad_x = card->portrait ? 6 : 11;
    lv_obj_t *col = ui_card_column(card, 4);
    lv_obj_set_style_pad_top(col, 10, 0);
    lv_obj_set_style_pad_bottom(col, 12, 0);
    lv_obj_set_style_pad_left(col, pad_x, 0);
    lv_obj_set_style_pad_right(col, pad_x, 0);

    // Header: back, the field, Done.
    lv_obj_t *header = ui_flex(col, true, 8);
    lv_obj_set_size(header, LV_PCT(100), 44);
    lv_obj_set_style_margin_bottom(header, 6, 0);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *back = ui_plain(header);
    lv_obj_set_size(back, 44, 44);
    lv_obj_set_clickable(back, true);
    lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *chevron = lv_line_create(back);
    lv_obj_remove_style_all(chevron);
    lv_obj_set_clickable(chevron, false);
    lv_obj_set_size(chevron, 12, 18);
    lv_line_set_points(chevron, CHEVRON, 3);
    lv_obj_set_style_line_width(chevron, 3, 0);
    lv_obj_set_style_line_color(chevron, UI_COLOR_VIOLET, 0);
    lv_obj_center(chevron);

    lv_obj_t *field = ui_plain(header);
    s.field = field;
    lv_obj_set_size(field, 0, 44);
    lv_obj_set_flex_grow(field, 1);
    lv_obj_set_style_radius(field, 3, 0);
    lv_obj_set_style_border_width(field, 1, 0);
    lv_obj_set_style_border_color(field, UI_COLOR_VIOLET_LINE, 0);
    lv_obj_set_style_pad_hor(field, 12, 0);
    lv_obj_set_flex_flow(field, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(field, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    s.name = ui_label(field, "", &slate_font_17, UI_COLOR_BONE);
    s.caret = ui_plain(field);
    lv_obj_set_size(s.caret, 2, 18);
    lv_obj_set_style_bg_color(s.caret, UI_COLOR_VIOLET, 0);
    lv_obj_set_style_bg_opa(s.caret, LV_OPA_COVER, 0);
    s.hint = ui_label(field, "", &slate_font_17, UI_COLOR_MUTED);
    lv_obj_set_style_margin_left(s.hint, 2, 0);
    // The count sits at the right edge of the field.
    s.count = ui_label(field, "", &slate_font_13, UI_COLOR_MUTED);
    lv_obj_set_ignore_layout(s.count, true);
    lv_obj_align(s.count, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t *done = ui_button(header, "Done", &slate_font_17, UI_BTN_PRIMARY, done_cb, NULL);
    lv_obj_set_style_pad_hor(done, 20, 0);

    // Keys: 20 half-key columns, absolute positions (the unit may be fractional
    // in portrait, where the keys are about 29 px wide).
    const int32_t total_w = card->w - 2 * pad_x;
    lv_obj_t *kb = ui_plain(col);
    lv_obj_set_size(kb, total_w, 4 * KEY_H + 3 * 4);
    const float unit = (float)(total_w + KEY_GAP) / COLS;
    for (int i = 0; i < KEY_COUNT; i++) {
        const slot_t sl = slot_of(i);
        const int32_t x0 = (int32_t)(sl.col * unit + 0.5f);
        const int32_t x1 = (int32_t)((sl.col + sl.span) * unit + 0.5f) - KEY_GAP;
        make_key(kb, i, x0, x1 - x0, sl.row * (KEY_H + 4));
    }
    show_keys();
    show_name();
}

const ui_card_def_t UI_CARD_DEF_KEYBOARD = { .name = "keyboard", .build = build };
