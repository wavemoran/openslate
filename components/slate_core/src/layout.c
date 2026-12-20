#include "slate_layout.h"

#include <string.h>

#define SCREEN_LONG  480
#define SCREEN_SHORT 320
#define SMALL_W      239
#define SMALL_H      159
#define BIG_H        239

static slate_panel_t panel(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t rotation)
{
    slate_panel_t p = { x, y, w, h, rotation };
    return p;
}

static slate_rect_t rect(int16_t x, int16_t y, int16_t w, int16_t h)
{
    slate_rect_t r = { x, y, w, h };
    return r;
}

bool slate_layout_compute(slate_layout_t *layout, uint8_t player_count)
{
    return slate_layout_compute_facing(layout, player_count, false);
}

bool slate_layout_compute_facing(slate_layout_t *layout, uint8_t player_count, bool same_way)
{
    if (player_count < 1 || player_count > SLATE_MAX_PLAYERS) {
        return false;
    }
    slate_layout_t l;
    memset(&l, 0, sizeof(l));
    l.player_count = player_count;
    if (player_count == 1) {
        l.width = SCREEN_LONG;
        l.height = SCREEN_SHORT;
        l.panel[0] = panel(0, 0, SCREEN_LONG, SCREEN_SHORT, 0);
        l.menu_valid = true;
        l.menu = rect(420, 260, 52, 52);
    } else if (player_count == 2) {
        l.width = SCREEN_SHORT;
        l.height = SCREEN_LONG;
        l.panel[0] = panel(0, BIG_H + SLATE_SEAM_PX, SCREEN_SHORT, BIG_H, 0);   // P1 near (bottom)
        l.panel[1] = panel(0, 0, SCREEN_SHORT, BIG_H, same_way ? 0 : 180);       // P2 far (top)
        l.hub_valid = true;
        l.hub = rect(118, 218, 84, 44);
        l.seam_count = 1;
        l.seam[0] = rect(0, BIG_H, SCREEN_SHORT, SLATE_SEAM_PX);
    } else {
        l.width = SCREEN_LONG;
        l.height = SCREEN_SHORT;
        l.panel[0] = panel(0, SMALL_H + SLATE_SEAM_PX, SMALL_W, SMALL_H, 0);                  // P1 near-left
        l.panel[1] = panel(SMALL_W + SLATE_SEAM_PX, SMALL_H + SLATE_SEAM_PX, SMALL_W, SMALL_H, 0);  // P2 near-right
        l.panel[2] = panel(0, 0, SMALL_W, SMALL_H, 180);                                      // P3 far-left
        if (player_count == 4) {
            l.panel[3] = panel(SMALL_W + SLATE_SEAM_PX, 0, SMALL_W, SMALL_H, 180);            // P4 far-right
        } else {
            l.empty_valid = true;
            l.empty = rect(SMALL_W + SLATE_SEAM_PX, 0, SMALL_W, SMALL_H);                     // far-right is empty
        }
        l.hub_valid = true;
        l.hub = rect(198, 138, 84, 44);
        l.seam_count = 2;
        l.seam[0] = rect(SMALL_W, 0, SLATE_SEAM_PX, SCREEN_SHORT);
        l.seam[1] = rect(0, SMALL_H, SCREEN_LONG, SLATE_SEAM_PX);
    }
    *layout = l;
    return true;
}

static bool in_rect(const slate_rect_t *r, int16_t x, int16_t y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static bool in_panel(const slate_panel_t *p, int16_t x, int16_t y)
{
    const slate_rect_t r = { p->x, p->y, p->w, p->h };
    return in_rect(&r, x, y);
}

static int panel_at(const slate_layout_t *layout, int16_t x, int16_t y)
{
    for (uint8_t i = 0; i < layout->player_count; i++) {
        if (in_panel(&layout->panel[i], x, y)) {
            return i;
        }
    }
    return -1;
}

int slate_layout_hit(const slate_layout_t *layout, int16_t x, int16_t y)
{
    if ((layout->hub_valid && in_rect(&layout->hub, x, y)) ||
        (layout->menu_valid && in_rect(&layout->menu, x, y))) {
        return -1;
    }
    return panel_at(layout, x, y);    // seams and the empty seat belong to no panel
}

int slate_layout_hub_opener(const slate_layout_t *layout, int16_t x, int16_t y)
{
    if (!layout->hub_valid || !in_rect(&layout->hub, x, y)) {
        return panel_at(layout, x, y);
    }
    // A hub hold always opens for a near seat (owner decision 2026-11-30: touch
    // scatters about 10 px, too much to tell the hub's halves apart). P1 is near
    // (left in 3P / 4P); P2 is near-right in 3P / 4P.
    if (layout->player_count > 2 && x >= layout->hub.x + layout->hub.w / 2) {
        return 1;
    }
    return 0;
}

bool slate_layout_to_local(const slate_layout_t *layout, uint8_t player, int16_t x, int16_t y,
                           int16_t *lx, int16_t *ly, int16_t *lw, int16_t *lh)
{
    if (player >= layout->player_count) {
        return false;
    }
    const slate_panel_t *p = &layout->panel[player];
    const int16_t dx = (int16_t)(x - p->x);
    const int16_t dy = (int16_t)(y - p->y);
    if (p->rotation == 180) {
        *lx = (int16_t)(p->w - 1 - dx);
        *ly = (int16_t)(p->h - 1 - dy);
    } else {
        *lx = dx;
        *ly = dy;
    }
    *lw = p->w;
    *lh = p->h;
    return true;
}

// The hub in the player's frame (it may extend past the frame's edges).
static slate_rect_t hub_local(const slate_layout_t *layout, const slate_panel_t *p)
{
    const slate_rect_t *h = &layout->hub;
    slate_rect_t r = { (int16_t)(h->x - p->x), (int16_t)(h->y - p->y), h->w, h->h };
    if (p->rotation == 180) {
        r.x = (int16_t)(p->w - r.x - r.w);
        r.y = (int16_t)(p->h - r.y - r.h);
    }
    return r;
}

// The line under an ambiguous number stays this far from what lies below it: the screen edge,
// or the 1P timer pill (top 272) or the hub in P2's upright frame.
#define UNDERLINE_EDGE_PX  8
#define UNDERLINE_CLEAR_PX 3
#define SOLO_PILL_TOP      272

// 2P, P2 upright (hub at the bottom of its frame): the running change and the area.
#define FLIPPED_CHANGE_TOP 37
#define FLIPPED_AREA_TOP   60

static bool intersects(const slate_rect_t *a, const slate_rect_t *b)
{
    return a->w > 0 && a->h > 0 && b->w > 0 && b->h > 0 &&
           a->x < b->x + b->w && b->x < a->x + a->w &&
           a->y < b->y + b->h && b->y < a->y + a->h;
}

bool slate_layout_panel_placement(const slate_layout_t *layout, uint8_t player, uint8_t icon_count,
                                  slate_placement_t *placement)
{
    if (player >= layout->player_count) {
        return false;
    }
    const slate_panel_t *p = &layout->panel[player];
    const bool solo = layout->player_count == 1;
    const bool big = layout->player_count == 2;
    if (icon_count > 3) {
        icon_count = 3;
    }

    slate_placement_t m;
    memset(&m, 0, sizeof(m));
    m.frame_w = p->w;
    m.frame_h = p->h;
    m.area_bottom = p->h;
    m.underline_limit = (int16_t)(p->h - UNDERLINE_EDGE_PX);
    int16_t icon_top, icon_margin, name_top, name_right_margin = 12;
    if (solo) {
        m.icon_w = 40; m.icon_h = 45; m.icon_gap = 4;
        icon_top = 14; icon_margin = 16; name_top = 22;
        m.underline_limit = (int16_t)(SOLO_PILL_TOP - UNDERLINE_CLEAR_PX);
        m.change_top = 62; m.area_top = 37; m.hint_inset = 22; m.damage_px = 236;
    } else if (big) {
        m.icon_w = 28; m.icon_h = 32; m.icon_gap = 3;
        icon_top = 12; icon_margin = 6; name_top = 12;
        m.change_top = 52; m.area_top = 65; m.hint_inset = 16; m.damage_px = 200;
    } else {
        m.icon_w = 16; m.icon_h = 18; m.icon_gap = 3;
        icon_top = 10; icon_margin = 10; name_top = 10;
        m.change_top = 30; m.area_top = 30; m.hint_inset = 12; m.damage_px = 88;
    }

    slate_rect_t hub = { 0, 0, 0, 0 };
    if (layout->hub_valid) {
        hub = hub_local(layout, p);
    }
    if (big && hub.y > p->h / 2) {
        // 2P, P2 drawn upright for P1 ("same way"): the frame's top is the panel's far
        // edge and the hub sits at the bottom, so the name has the top row to itself and
        // the damage area ends at the hub (SPEC section 4).
        m.change_top = FLIPPED_CHANGE_TOP;
        m.area_top = FLIPPED_AREA_TOP;
        m.area_bottom = hub.y;
        m.underline_limit = (int16_t)(hub.y - UNDERLINE_CLEAR_PX);
    }

    // Icons: top left, mirrored to the top right if the hub would cover them.
    const int16_t stack_h = icon_count == 0 ? 0
        : (int16_t)(icon_count * m.icon_h + (icon_count - 1) * m.icon_gap);
    const int16_t stack_w = icon_count == 0 ? 0 : m.icon_w;
    m.icon_side = SLATE_ICONS_LEFT;
    m.icons = rect(icon_margin, icon_top, stack_w, stack_h);
    if (intersects(&m.icons, &hub)) {
        m.icon_side = SLATE_ICONS_RIGHT;
        m.icons.x = (int16_t)(p->w - icon_margin - m.icon_w);
    }

    // Name: centered at the top, right-aligned in 2P.
    if (big) {
        m.name_align = SLATE_NAME_RIGHT;
        m.name = rect((int16_t)(p->w - name_right_margin - SLATE_NAME_BOX_W), name_top,
                      SLATE_NAME_BOX_W, SLATE_NAME_BOX_H);
    } else {
        m.name_align = SLATE_NAME_CENTER;
        m.name = rect((int16_t)((p->w - SLATE_NAME_BOX_W) / 2), name_top,
                      SLATE_NAME_BOX_W, SLATE_NAME_BOX_H);
    }
    if (intersects(&m.name, &hub)) {
        const int16_t shift = (int16_t)(hub.y + hub.h + SLATE_SEAM_PX - m.name.y);
        m.name.y = (int16_t)(m.name.y + shift);
        m.change_top = (int16_t)(m.change_top + shift);
        m.area_top = (int16_t)(m.area_top + shift);
    }
    *placement = m;
    return true;
}

// ---- Name fitting ----

slate_name_size_t slate_name_size(int16_t avail, int16_t w_big, int16_t w_mid, int16_t w17, int16_t w13)
{
    if (w_big > 0 && w_big <= avail) {
        return SLATE_NAME_SIZE_BIG;
    }
    if (w_mid > 0 && w_mid <= avail) {
        return SLATE_NAME_SIZE_MID;
    }
    if (w17 <= avail) {
        return SLATE_NAME_SIZE_17;
    }
    return w13 <= avail ? SLATE_NAME_SIZE_13 : SLATE_NAME_SIZE_13_CUT;
}

uint8_t slate_name_keep(const int16_t *kept, uint8_t n, int16_t ellipsis_w, int16_t avail)
{
    for (uint8_t k = n; k > 0; k--) {
        if (kept[k] + ellipsis_w <= avail) {
            return k;
        }
    }
    return 0;
}

// Narrow the room [*left, *right] (frame x) around an obstacle that shares the
// name's row: one whose center is left of `mid` limits the left side.
static void limit_room(const slate_rect_t *o, int16_t row_y, int16_t mid, int16_t *left, int16_t *right)
{
    if (o->w <= 0 || o->h <= 0 || o->y >= row_y + SLATE_NAME_BOX_H || row_y >= o->y + o->h) {
        return;
    }
    if (o->x + o->w / 2 < mid) {
        const int16_t edge = (int16_t)(o->x + o->w + SLATE_NAME_CLEAR_PX);
        *left = edge > *left ? edge : *left;
    } else {
        const int16_t edge = (int16_t)(o->x - SLATE_NAME_CLEAR_PX);
        *right = edge < *right ? edge : *right;
    }
}

bool slate_layout_name_fit(const slate_layout_t *layout, uint8_t player, uint8_t icon_count, int16_t battery_w,
                           int16_t w_big, int16_t w_mid, int16_t w17, int16_t w13, slate_name_fit_t *fit)
{
    slate_placement_t pl;
    if (!slate_layout_panel_placement(layout, player, icon_count, &pl)) {
        return false;
    }
    slate_rect_t hub = { 0, 0, 0, 0 };
    if (layout->hub_valid) {
        hub = hub_local(layout, &layout->panel[player]);
    }
    slate_name_fit_t f;
    memset(&f, 0, sizeof(f));
    f.align = pl.name_align;
    int16_t y = pl.name.y;
    int16_t left = SLATE_NAME_CLEAR_PX, right, mid;

    if (pl.name_align == SLATE_NAME_RIGHT) {
        right = (int16_t)(pl.name.x + pl.name.w);   // the name ends at the right margin
        mid = right;
        limit_room(&pl.icons, y, mid, &left, &right);
        limit_room(&hub, y, mid, &left, &right);
        const int16_t first = w_big > 0 ? w_big : w17;   // the largest size is kept over shrinking
        if (first > right - left && hub.w > 0 && y < hub.y + hub.h && hub.y < y + SLATE_NAME_BOX_H) {
            // Beside the hub the largest size does not fit: below the hub's edge.
            y = (int16_t)(hub.y + hub.h + SLATE_NAME_BELOW_HUB_PX);
            f.below_hub = true;
            left = SLATE_NAME_CLEAR_PX;
            limit_room(&pl.icons, y, mid, &left, &right);
        }
        f.box = (slate_rect_t){ left, y, (int16_t)(right - left), SLATE_NAME_BOX_H };
    } else {
        right = (int16_t)(pl.frame_w - SLATE_NAME_CLEAR_PX);
        mid = (int16_t)(pl.frame_w / 2);
        limit_room(&pl.icons, y, mid, &left, &right);
        limit_room(&hub, y, mid, &left, &right);
        if (battery_w > 0) {
            const int16_t edge = (int16_t)(pl.frame_w - SLATE_BATTERY_RIGHT_1P - battery_w - SLATE_NAME_CLEAR_PX);
            right = edge < right ? edge : right;
        }
        int16_t half = (int16_t)(mid - left < right - mid ? mid - left : right - mid);
        half = half < 0 ? 0 : half;
        f.box = (slate_rect_t){ (int16_t)(mid - half), y, (int16_t)(2 * half), SLATE_NAME_BOX_H };
    }
    f.avail_w = f.box.w;
    f.size = (uint8_t)slate_name_size(f.avail_w, w_big, w_mid, w17, w13);
    *fit = f;
    return true;
}

slate_rect_t slate_layout_name_hit(const slate_name_fit_t *fit, int16_t text_w)
{
    int16_t w = (int16_t)(text_w + 2 * SLATE_NAME_HIT_PAD);
    w = w < SLATE_NAME_HIT_MIN ? SLATE_NAME_HIT_MIN : w;
    const int16_t right_edge = (int16_t)(fit->box.x + fit->box.w);
    const int16_t x = (int16_t)(fit->align == SLATE_NAME_RIGHT
        ? right_edge + SLATE_NAME_HIT_PAD - w
        : fit->box.x + fit->box.w / 2 - w / 2);
    int16_t y = (int16_t)(fit->box.y + fit->box.h / 2 - SLATE_NAME_HIT_MIN / 2);
    y = y < 0 ? 0 : y;
    return (slate_rect_t){ x, y, w, SLATE_NAME_HIT_MIN };
}

bool slate_layout_hold_opens_card(bool names_shown, bool is_hold, int16_t x, int16_t y, const slate_rect_t *spot)
{
    return !names_shown && is_hold && x >= spot->x && x < spot->x + spot->w && y >= spot->y && y < spot->y + spot->h;
}
