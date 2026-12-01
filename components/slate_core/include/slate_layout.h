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

// Player whose panel contains the point, or -1 for the hub or menu button, a
// seam, the empty seat, or outside the board. Use this for counting taps.
int slate_layout_hit(const slate_layout_t *layout, int16_t x, int16_t y);

// Which player opened the ring menu by holding at (x, y). Outside the hub it
// is the panel under the point (-1 outside every panel and on the menu
// button; a seam or the empty seat outside the hub gives -1). Inside the hub
// the near seats are favored: only the hub's far third (y < hub.y + hub.h / 3,
// the top) counts as the far side; the rest counts as the near side. Left or
// right follows x (x < hub center is left). If that seat is empty (3P far
// right) the nearest existing panel by distance is used (ties go to the lower
// index). In 2P there is one seat per side.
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
    int16_t area_top;           // top of the damage and -/+ hints area; it runs to the frame bottom
    int16_t hint_inset;         // -/+ hints sit this far from the left and right edges
    int16_t damage_px;          // damage font size: 88 small frames, 128 big and 1P
} slate_placement_t;

// Placement for a player with icon_count picked icons (0..3, larger values
// are treated as 3). Small frames (3P, 4P: 239 x 159) use 16 x 18 icons, big
// frames (2P: 320 x 239) 20 x 22, and the 1P frame (480 x 320) 22 x 24.
// Rule 1: icons go top left unless their stack, seen on the screen, overlaps
// the hub; then they mirror to the top right. Rule 2: if the hub overlaps the
// name box, the name moves down below the hub, and the running change and
// damage area move down by the same amount. 2P names are right-aligned. The
// hub's position comes from the layout, nothing is hard-coded per seat.
// Returns false for a player not in the layout.
bool slate_layout_panel_placement(const slate_layout_t *layout, uint8_t player, uint8_t icon_count,
                                  slate_placement_t *placement);

#ifdef __cplusplus
}
#endif
