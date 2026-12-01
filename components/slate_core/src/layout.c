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
        l.panel[1] = panel(0, 0, SCREEN_SHORT, BIG_H, 180);                      // P2 far (top)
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

// Squared distance from a point to the nearest pixel of a panel.
static int32_t distance_sq(const slate_panel_t *p, int16_t x, int16_t y)
{
    int32_t dx = 0, dy = 0;
    if (x < p->x) {
        dx = p->x - x;
    } else if (x > p->x + p->w - 1) {
        dx = x - (p->x + p->w - 1);
    }
    if (y < p->y) {
        dy = p->y - y;
    } else if (y > p->y + p->h - 1) {
        dy = y - (p->y + p->h - 1);
    }
    return dx * dx + dy * dy;
}

static int nearest_panel(const slate_layout_t *layout, int16_t x, int16_t y)
{
    int best = 0;
    int32_t best_d = distance_sq(&layout->panel[0], x, y);
    for (uint8_t i = 1; i < layout->player_count; i++) {
        const int32_t d = distance_sq(&layout->panel[i], x, y);
        if (d < best_d) {   // strict: ties keep the lower index
            best = i;
            best_d = d;
        }
    }
    return best;
}

int slate_layout_hub_opener(const slate_layout_t *layout, int16_t x, int16_t y)
{
    if (!layout->hub_valid || !in_rect(&layout->hub, x, y)) {
        return panel_at(layout, x, y);
    }
    // Far side = top (smaller y): only the hub's top third. Near seats are the
    // panels in the bottom half; seats are picked by x within a side.
    const bool far_side = y < layout->hub.y + layout->hub.h / 3;
    const bool right = x >= layout->hub.x + layout->hub.w / 2;
    int seat = -1;
    for (uint8_t i = 0; i < layout->player_count; i++) {
        const slate_panel_t *p = &layout->panel[i];
        const bool p_far = p->rotation == 180;
        const bool p_right = layout->player_count > 2 && p->x > 0;
        if (p_far == far_side && (layout->player_count == 2 || p_right == right)) {
            seat = i;
        }
    }
    return seat >= 0 ? seat : nearest_panel(layout, x, y);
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
    int16_t icon_top, icon_margin, name_top, name_right_margin = 12;
    if (solo) {
        m.icon_w = 22; m.icon_h = 24; m.icon_gap = 4;
        icon_top = 14; icon_margin = 16; name_top = 22;
        m.change_top = 62; m.area_top = 0; m.hint_inset = 22; m.damage_px = 128;
    } else if (big) {
        m.icon_w = 20; m.icon_h = 22; m.icon_gap = 3;
        icon_top = 12; icon_margin = 12; name_top = 12;
        m.change_top = 44; m.area_top = 40; m.hint_inset = 16; m.damage_px = 128;
    } else {
        m.icon_w = 16; m.icon_h = 18; m.icon_gap = 3;
        icon_top = 10; icon_margin = 10; name_top = 10;
        m.change_top = 30; m.area_top = 30; m.hint_inset = 12; m.damage_px = 88;
    }

    // Icons: top left, mirrored to the top right if the hub would cover them.
    const int16_t stack_h = icon_count == 0 ? 0
        : (int16_t)(icon_count * m.icon_h + (icon_count - 1) * m.icon_gap);
    const int16_t stack_w = icon_count == 0 ? 0 : m.icon_w;
    m.icon_side = SLATE_ICONS_LEFT;
    m.icons = rect(icon_margin, icon_top, stack_w, stack_h);
    slate_rect_t hub = { 0, 0, 0, 0 };
    if (layout->hub_valid) {
        hub = hub_local(layout, p);
    }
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
