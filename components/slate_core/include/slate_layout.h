// Screen layout for 1-4 players, in the spec's logical screen coordinates.
//
// All coordinates are the logical screen: 480 x 320 landscape for 1, 3 and 4
// players, 320 x 480 portrait for 2. The UI rotates the whole display for
// landscape; that is not this module's concern.
//
// The board lies flat between the players, so each panel's content is rotated
// to face its seat. Rotation is in degrees clockwise and is only ever 0
// (upright for a player at the bottom edge) or 180 (a player at the top edge).
//
// Players in clockwise order:
//   1P: 0 full screen (a menu button instead of a hub)
//   2P: 0 near/bottom (0), 1 far/top (180), hub on the seam
//   3P: the 4P board with the far-right seat empty:
//       0 near-left (0), 1 near-right (0), 2 far-left (180)
//   4P: 0 near-left (0), 1 near-right (0), 2 far-left (180), 3 far-right (180)
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "slate_game.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SLATE_SEAM_PX           2
#define SLATE_LAYOUT_MAX_SEAMS  2

typedef struct {
    int16_t x, y, w, h;
} slate_rect_t;

typedef struct {
    int16_t x, y, w, h;   // screen rectangle
    uint16_t rotation;    // 0 or 180
} slate_panel_t;

typedef struct {
    uint8_t player_count;
    int16_t width, height;                  // logical screen size
    slate_panel_t panel[SLATE_MAX_PLAYERS]; // only the first player_count are used
    bool hub_valid;                         // 2P, 3P, 4P
    slate_rect_t hub;
    bool menu_valid;                        // 1P only: the menu button
    slate_rect_t menu;
    bool empty_valid;                       // 3P only: the empty seat
    slate_rect_t empty;                     // not a player, not a counting target
    uint8_t seam_count;
    slate_rect_t seam[SLATE_LAYOUT_MAX_SEAMS];  // the AMBER seam lines between panels
} slate_layout_t;

// Fill *layout for 1 to 4 players with the fixed sizes from the UI spec (seam
// 2 px). Returns false (layout untouched) for any other player count.
bool slate_layout_compute(slate_layout_t *layout, uint8_t player_count);

// As slate_layout_compute, and for 2 players with same_way true P2's panel is
// upright (rotation 0), drawn for P1, instead of turned 180 toward the far
// player. Ignored for other player counts.
bool slate_layout_compute_facing(slate_layout_t *layout, uint8_t player_count, bool same_way);

// Player whose panel contains the point, or -1 for the hub or menu button, a
// seam, the empty seat, or outside the board. Use this for counting taps.
int slate_layout_hit(const slate_layout_t *layout, int16_t x, int16_t y);

// Which player opened the ring menu by holding at (x, y). Outside the hub it
// is the panel under the point (-1 outside every panel and on the menu
// button; a seam or the empty seat outside the hub gives -1). Inside the hub
// it is always a near seat: P1, or in 3P / 4P P2 when x is right of the hub
// center. Far players open their own card by holding their name.
int slate_layout_hub_opener(const slate_layout_t *layout, int16_t x, int16_t y);

// Convert a screen point to the player's own frame: origin at the top-left as
// the player sees it, x to their right, y down. *lw and *lh receive the
// frame's size. The point may lie outside the panel (coordinates then fall
// outside 0..lw-1 / 0..lh-1), so a drag that leaves the panel keeps working.
// Returns false for a player not in the layout.
bool slate_layout_to_local(const slate_layout_t *layout, uint8_t player, int16_t x, int16_t y,
                           int16_t *lx, int16_t *ly, int16_t *lw, int16_t *lh);

// Frame sizes and metrics (SPEC section 4).
typedef enum {
    SLATE_ICONS_LEFT = 0,
    SLATE_ICONS_RIGHT,
} slate_icon_side_t;

typedef enum {
    SLATE_NAME_CENTER = 0,  // centered horizontally at name.y
    SLATE_NAME_RIGHT,       // right-aligned, ending at name.x + name.w
} slate_name_align_t;

// Nominal size of the name box used to test for overlap with the hub (about
// eight characters at 17 px). Longer names are the UI's to clip.
#define SLATE_NAME_BOX_W 96
#define SLATE_NAME_BOX_H 22

// Where the counter's pieces go, in the player's own frame (origin top-left as
// the player sees it).
typedef struct {
    int16_t frame_w, frame_h;
    // Aspect icons, stacked vertically in pick order starting at icons.y.
    // icons is the stack's bounding rectangle (empty, w = h = 0, when the
    // player has no icons; x is still on the chosen side).
    uint8_t icon_side;          // slate_icon_side_t
    slate_rect_t icons;
    int16_t icon_w, icon_h, icon_gap;
    // Name text box (nominal size, see SLATE_NAME_BOX_W) and how it aligns.
    uint8_t name_align;         // slate_name_align_t
    slate_rect_t name;
    int16_t change_top;         // top of the running change (28 px text, centered)
    int16_t area_top;           // top of the damage and -/+ hints area
    int16_t underline_limit;    // the first row the line under an ambiguous number must not reach
    int16_t area_bottom;        // its bottom: the frame bottom, or the hub's top for P2 upright in 2P
    int16_t hint_inset;         // -/+ hints sit this far from the left and right edges
    int16_t damage_px;          // damage font size: 88 small frames, 200 2P, 236 1P
} slate_placement_t;

// Placement for a player with icon_count picked icons (0..3, larger values
// are treated as 3). Small frames (3P, 4P: 239 x 159) use 16 x 18 icons, big
// frames (2P: 320 x 239) 28 x 32, and the 1P frame (480 x 320) 40 x 45.
// Rule 1: icons go top left unless their stack, seen on the screen, overlaps
// the hub; then they mirror to the top right. Rule 2: if the hub overlaps the
// name box, the name moves down below the hub, and the running change and
// damage area move down by the same amount. 2P names are right-aligned. The
// hub's position comes from the layout, nothing is hard-coded per seat.
// Returns false for a player not in the layout.
bool slate_layout_panel_placement(const slate_layout_t *layout, uint8_t player, uint8_t icon_count,
                                  slate_placement_t *placement);


// ---- Name fitting (owner decision 2026-12-19: names up to 16 characters) ----
//
// The name is shown in the largest size that fits the room it has: in 1P a
// larger size first (when the UI has one), then 17 px, then 13 px, and last
// 13 px cut with an ellipsis. The UI measures the text and hands the widths in;
// this module decides the size and the place.
typedef enum {
    SLATE_NAME_SIZE_BIG = 0,   // 1P 28 px, 2P 22 px (the UI's largest, none elsewhere)
    SLATE_NAME_SIZE_MID,       // 1P 22 px (none elsewhere)
    SLATE_NAME_SIZE_17,
    SLATE_NAME_SIZE_13,
    SLATE_NAME_SIZE_13_CUT,    // 13 px, cut with "..." (U+2026) to fit
} slate_name_size_t;

#define SLATE_NAME_CLEAR_PX    8    // distance kept from icons, hub, battery and the panel edge
#define SLATE_NAME_HIT_MIN     44   // the name's touch target is at least this tall and wide
#define SLATE_NAME_HIT_PAD     8    // the target grows this far past the text on each side
#define SLATE_NAME_BELOW_HUB_PX 8   // 2P: the name row starts this far below the hub's edge
#define SLATE_BATTERY_RIGHT_1P 16   // the 1P battery's distance from the right edge

typedef struct {
    uint8_t size;            // slate_name_size_t
    bool below_hub;          // 2P: moved down under the hub's edge
    int16_t avail_w;         // the width the text may use (box.w)
    slate_rect_t box;        // that room in the player's frame; the text is centered in it
                             // (SLATE_NAME_CENTER) or ends at its right edge (SLATE_NAME_RIGHT)
    uint8_t align;           // slate_name_align_t
} slate_name_fit_t;

// The size for a room `avail` wide, given the text's width in each size. w_big
// and w_mid are 0 where there is no such larger size.
slate_name_size_t slate_name_size(int16_t avail, int16_t w_big, int16_t w_mid, int16_t w17, int16_t w13);

// How many characters to keep when a name must be cut: the most whose width
// (kept[i] = width of i kept characters, i = 0..n) plus the ellipsis fits in
// avail. 0 if even one does not fit.
uint8_t slate_name_keep(const int16_t *kept, uint8_t n, int16_t ellipsis_w, int16_t avail);

// Place a player's name. 1P, 3P, 4P: centered, in the widest room symmetric
// around the frame's center that keeps SLATE_NAME_CLEAR_PX from the icons, the
// hub, the panel edge and (1P) the battery, `battery_w` wide (0 for none) at
// the top right. 2P: right aligned beside the hub if the largest size fits
// there with 8 px to spare; otherwise moved down to below the hub's edge
// (SLATE_NAME_BELOW_HUB_PX clear of it, clear of the icons; the running change
// sits further down), and only then the smaller sizes. Widths are the text's
// at each size (w_big and w_mid 0 for none). Returns false for a player not in
// the layout.
bool slate_layout_name_fit(const slate_layout_t *layout, uint8_t player, uint8_t icon_count, int16_t battery_w,
                           int16_t w_big, int16_t w_mid, int16_t w17, int16_t w13, slate_name_fit_t *fit);

// Names off (owner decision 2026-12-19): a hold whose press point (the player's
// frame) lies on the name's spot (the target slate_layout_name_hit gives) still
// opens the player's card; every other press there counts like the rest of the
// panel. True when this hold should open the card: names are off, it is a hold
// and the point is inside `spot`.
bool slate_layout_hold_opens_card(bool names_shown, bool is_hold, int16_t x, int16_t y, const slate_rect_t *spot);

// The touch target of a name whose text is text_w wide and sits in `fit`: the
// text plus SLATE_NAME_HIT_PAD each side (at least 44 wide) and 44 tall around
// the name row, kept inside the frame's top. Same frame as the fit.
slate_rect_t slate_layout_name_hit(const slate_name_fit_t *fit, int16_t text_w);

#ifdef __cplusplus
}
#endif
