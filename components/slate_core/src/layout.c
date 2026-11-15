#include "slate_layout.h"

static slate_panel_t panel(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t rotation)
{
    slate_panel_t p = { x, y, w, h, rotation };
    return p;
}

// Split `total` into two parts separated by `gap`; the second gets any odd pixel.
static void split(int16_t total, int16_t gap, int16_t *first, int16_t *second)
{
    *first = (int16_t)((total - gap) / 2);
    *second = (int16_t)(total - gap - *first);
}

static bool fits(const slate_layout_t *layout)
{
    for (uint8_t i = 0; i < layout->player_count; i++) {
        if (layout->panel[i].w < 1 || layout->panel[i].h < 1) {
            return false;
        }
    }
    return true;
}

bool slate_layout_compute(slate_layout_t *layout, int16_t width, int16_t height,
                          uint8_t player_count, slate_layout_3p_t variant, int16_t gap)
{
    if (player_count < 1 || player_count > SLATE_MAX_PLAYERS || width < 1 || height < 1 ||
        gap < 0 || (player_count == 3 && (unsigned)variant >= SLATE_LAYOUT_3P_COUNT)) {
        return false;
    }
    slate_layout_t l = { .player_count = player_count };
    int16_t top_h, bottom_h, left_w, right_w;
    split(height, gap, &top_h, &bottom_h);
    split(width, gap, &left_w, &right_w);
    const int16_t row2_y = (int16_t)(top_h + gap);
    const int16_t col2_x = (int16_t)(left_w + gap);

    switch (player_count) {
    case 1:
        l.panel[0] = panel(0, 0, width, height, 0);
        break;
    case 2:
        l.panel[0] = panel(0, 0, width, top_h, 180);
        l.panel[1] = panel(0, row2_y, width, bottom_h, 0);
        break;
    case 3:
        if (variant == SLATE_LAYOUT_3P_TOP_SINGLE) {
            l.panel[0] = panel(0, 0, width, top_h, 180);
            l.panel[1] = panel(col2_x, row2_y, right_w, bottom_h, 270);
            l.panel[2] = panel(0, row2_y, left_w, bottom_h, 90);
        } else {
            l.panel[0] = panel(0, row2_y, width, bottom_h, 0);
            l.panel[1] = panel(0, 0, left_w, top_h, 90);
            l.panel[2] = panel(col2_x, 0, right_w, top_h, 270);
        }
        break;
    default:
        l.panel[0] = panel(0, 0, left_w, top_h, 90);
        l.panel[1] = panel(col2_x, 0, right_w, top_h, 270);
        l.panel[2] = panel(col2_x, row2_y, right_w, bottom_h, 270);
        l.panel[3] = panel(0, row2_y, left_w, bottom_h, 90);
        break;
    }
    if (!fits(&l)) {
        return false;
    }
    *layout = l;
    return true;
}

int slate_layout_hit(const slate_layout_t *layout, int16_t x, int16_t y)
{
    for (uint8_t i = 0; i < layout->player_count; i++) {
        const slate_panel_t *p = &layout->panel[i];
        if (x >= p->x && x < p->x + p->w && y >= p->y && y < p->y + p->h) {
            return i;
        }
    }
    return -1;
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
    switch (p->rotation) {
    case 90:
        *lx = dy;
        *ly = (int16_t)(p->w - 1 - dx);
        break;
    case 180:
        *lx = (int16_t)(p->w - 1 - dx);
        *ly = (int16_t)(p->h - 1 - dy);
        break;
    case 270:
        *lx = (int16_t)(p->h - 1 - dy);
        *ly = dx;
        break;
    default:
        *lx = dx;
        *ly = dy;
        break;
    }
    const bool swap = p->rotation == 90 || p->rotation == 270;
    *lw = swap ? p->h : p->w;
    *lh = swap ? p->w : p->h;
    return true;
}
