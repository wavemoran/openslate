#include "slate_layout.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static slate_layout_t L;

static void compute(uint8_t n)
{
    TEST_ASSERT_TRUE(slate_layout_compute(&L, n));
}

static void expect_rect(const slate_rect_t *r, int x, int y, int w, int h)
{
    TEST_ASSERT_EQUAL_INT16(x, r->x);
    TEST_ASSERT_EQUAL_INT16(y, r->y);
    TEST_ASSERT_EQUAL_INT16(w, r->w);
    TEST_ASSERT_EQUAL_INT16(h, r->h);
}

static void expect_panel(int i, int x, int y, int w, int h, int rot)
{
    TEST_ASSERT_EQUAL_INT16(x, L.panel[i].x);
    TEST_ASSERT_EQUAL_INT16(y, L.panel[i].y);
    TEST_ASSERT_EQUAL_INT16(w, L.panel[i].w);
    TEST_ASSERT_EQUAL_INT16(h, L.panel[i].h);
    TEST_ASSERT_EQUAL_UINT16(rot, L.panel[i].rotation);
}

static void test_rejects_bad_player_counts(void)
{
    slate_layout_t before = L;
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 0));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 5));
    TEST_ASSERT_EQUAL_MEMORY(&before, &L, sizeof(L));
}

static void test_one_player(void)
{
    compute(1);
    TEST_ASSERT_EQUAL_UINT8(1, L.player_count);
    TEST_ASSERT_EQUAL_INT16(480, L.width);
    TEST_ASSERT_EQUAL_INT16(320, L.height);
    expect_panel(0, 0, 0, 480, 320, 0);
    TEST_ASSERT_FALSE(L.hub_valid);
    TEST_ASSERT_TRUE(L.menu_valid);
    expect_rect(&L.menu, 420, 260, 52, 52);
    TEST_ASSERT_FALSE(L.empty_valid);
    TEST_ASSERT_EQUAL_UINT8(0, L.seam_count);
}

static void test_two_players(void)
{
    compute(2);
    TEST_ASSERT_EQUAL_INT16(320, L.width);
    TEST_ASSERT_EQUAL_INT16(480, L.height);
    expect_panel(0, 0, 241, 320, 239, 0);     // P1 near (bottom)
    expect_panel(1, 0, 0, 320, 239, 180);     // P2 far (top)
    TEST_ASSERT_TRUE(L.hub_valid);
    expect_rect(&L.hub, 118, 218, 84, 44);
    TEST_ASSERT_FALSE(L.menu_valid);
    TEST_ASSERT_FALSE(L.empty_valid);
    TEST_ASSERT_EQUAL_UINT8(1, L.seam_count);
    expect_rect(&L.seam[0], 0, 239, 320, 2);
}

static void test_four_players(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT16(480, L.width);
    TEST_ASSERT_EQUAL_INT16(320, L.height);
    expect_panel(0, 0, 161, 239, 159, 0);       // P1 near-left
    expect_panel(1, 241, 161, 239, 159, 0);     // P2 near-right
    expect_panel(2, 0, 0, 239, 159, 180);       // P3 far-left
    expect_panel(3, 241, 0, 239, 159, 180);     // P4 far-right
    TEST_ASSERT_TRUE(L.hub_valid);
    expect_rect(&L.hub, 198, 138, 84, 44);
    TEST_ASSERT_FALSE(L.empty_valid);
    TEST_ASSERT_EQUAL_UINT8(2, L.seam_count);
    expect_rect(&L.seam[0], 239, 0, 2, 320);
    expect_rect(&L.seam[1], 0, 159, 480, 2);
}

static void test_three_players_use_the_4p_board_with_an_empty_seat(void)
{
    compute(3);
    TEST_ASSERT_EQUAL_UINT8(3, L.player_count);
    expect_panel(0, 0, 161, 239, 159, 0);
    expect_panel(1, 241, 161, 239, 159, 0);
    expect_panel(2, 0, 0, 239, 159, 180);
    expect_rect(&L.hub, 198, 138, 84, 44);
    TEST_ASSERT_TRUE(L.empty_valid);
    expect_rect(&L.empty, 241, 0, 239, 159);   // far-right is empty
    TEST_ASSERT_EQUAL_UINT8(2, L.seam_count);
    expect_rect(&L.seam[0], 239, 0, 2, 320);
    expect_rect(&L.seam[1], 0, 159, 480, 2);
}

static void test_rotations_are_only_0_or_180(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        compute(n);
        for (uint8_t i = 0; i < n; i++) {
            TEST_ASSERT_TRUE(L.panel[i].rotation == 0 || L.panel[i].rotation == 180);
        }
    }
}

static void test_panels_stay_on_the_board_and_do_not_overlap(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        compute(n);
        for (uint8_t i = 0; i < n; i++) {
            const slate_panel_t *a = &L.panel[i];
            TEST_ASSERT_TRUE(a->x >= 0 && a->y >= 0);
            TEST_ASSERT_TRUE(a->x + a->w <= L.width && a->y + a->h <= L.height);
            for (uint8_t j = (uint8_t)(i + 1); j < n; j++) {
                const slate_panel_t *b = &L.panel[j];
                const bool apart = a->x + a->w <= b->x || b->x + b->w <= a->x ||
                                   a->y + a->h <= b->y || b->y + b->h <= a->y;
                TEST_ASSERT_TRUE(apart);
            }
        }
    }
}

static void test_hit_finds_players(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hit(&L, 0, 0));
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hit(&L, 197, 158));
    TEST_ASSERT_EQUAL_INT(3, slate_layout_hit(&L, 241, 0));
    TEST_ASSERT_EQUAL_INT(3, slate_layout_hit(&L, 479, 158));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hit(&L, 479, 319));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 0, 319));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 100, 250));
}

static void test_hit_misses_seams_hub_and_outside(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 239, 50));      // vertical seam
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 240, 300));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 50, 159));      // horizontal seam
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 400, 160));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 198, 138));     // hub corners
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 281, 181));
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hit(&L, 197, 137));      // just outside the hub
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hit(&L, 282, 182));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, -1, 0));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 480, 0));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 0, 320));
}

static void test_hit_two_players(void)
{
    compute(2);
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hit(&L, 10, 10));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hit(&L, 319, 238));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 10, 239));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 10, 240));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 10, 241));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 160, 240));     // hub
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 160, 220));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 160, 262));
}

static void test_hit_one_player_menu_button(void)
{
    compute(1);
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 240, 160));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 420, 260));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 471, 311));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 419, 300));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 472, 311));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 450, 259));
}

static void test_hit_three_players_empty_seat_is_not_a_target(void)
{
    compute(3);
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 350, 50));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 241, 0));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hit(&L, 479, 158));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hit(&L, 300, 250));
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hit(&L, 100, 50));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hit(&L, 100, 250));
}

// Hub is x 198..281, y 138..181; its far third is y < 138 + 44/3 = 152; center x is 240.
static void test_hub_opener_4p_far_third_is_the_far_side(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 200, 138));   // far-left
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 239, 151));
    TEST_ASSERT_EQUAL_INT(3, slate_layout_hub_opener(&L, 240, 138));   // far-right
    TEST_ASSERT_EQUAL_INT(3, slate_layout_hub_opener(&L, 281, 151));
}

static void test_hub_opener_4p_middle_and_near_side_are_near(void)
{
    compute(4);
    // 14 px above the hub center (y 160 - 14 = 146) is still the far side; the center row is near.
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 200, 146));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 200, 152));   // first row past the far third
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 280, 152));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 239, 160));   // center, left of 240
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 240, 160));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 198, 181));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 281, 181));
}

static void test_hub_opener_outside_the_hub_is_the_panel_under_the_point(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 10, 10));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 197, 182));
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 197, 137));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hub_opener(&L, 239, 50));   // seam outside the hub
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hub_opener(&L, 50, 159));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hub_opener(&L, 481, 0));
}

static void test_hub_opener_on_the_seams_inside_the_hub_follows_the_rule(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 239, 145));   // vertical seam, far third, left
    TEST_ASSERT_EQUAL_INT(3, slate_layout_hub_opener(&L, 240, 145));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 239, 159));   // the crossing is near
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 265, 160));   // horizontal seam
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 215, 159));
}

static void test_hub_opener_two_players(void)
{
    compute(2);   // hub y 218..261, far third y < 218 + 14 = 232; P2 is the far (top) seat
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 160, 218));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 120, 231));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 120, 232));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 239));   // seam
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 261));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 160, 100));   // outside the hub
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 300));
}

static void test_hub_opener_three_players_empty_far_right_uses_the_nearest_panel(void)
{
    compute(3);
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 200, 140));   // far-left exists
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 280, 140));   // far-right is empty: near-right is closest
    TEST_ASSERT_EQUAL_INT(2, slate_layout_hub_opener(&L, 241, 151));   // far-right is empty; far-left is nearer than near-right
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 200, 175));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 275, 175));
    // Outside the hub the empty seat is still nobody.
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hub_opener(&L, 350, 50));
}

static void test_hub_opener_empty_seat_fallback_measures_distance_on_every_side(void)
{
    compute(3);
    // A hub moved over the lower left, in the near-left seat's area: a far-side right press
    // finds the far-right seat empty, so it picks the nearest panel, which is the one it is in.
    L.hub = (slate_rect_t){ 10, 170, 84, 44 };
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 80, 172));
}

static void test_hub_opener_one_player_has_no_hub(void)
{
    compute(1);
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 240, 160));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 440, 280));   // menu button: panel under it
}

static void test_to_local_upright_panel(void)
{
    compute(4);
    int16_t lx, ly, lw, lh;
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 1, 241, 161, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(0, lx);
    TEST_ASSERT_EQUAL_INT16(0, ly);
    TEST_ASSERT_EQUAL_INT16(239, lw);
    TEST_ASSERT_EQUAL_INT16(159, lh);
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 0, 100, 200, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(100, lx);
    TEST_ASSERT_EQUAL_INT16(39, ly);
}

static void test_to_local_rotated_panel(void)
{
    compute(4);
    int16_t lx, ly, lw, lh;
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 2, 0, 0, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(238, lx);
    TEST_ASSERT_EQUAL_INT16(158, ly);
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 3, 241 + 10, 20, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(228, lx);
    TEST_ASSERT_EQUAL_INT16(138, ly);
    TEST_ASSERT_EQUAL_INT16(239, lw);
    TEST_ASSERT_EQUAL_INT16(159, lh);
    compute(2);
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 1, 319, 238, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(0, lx);
    TEST_ASSERT_EQUAL_INT16(0, ly);
    TEST_ASSERT_EQUAL_INT16(320, lw);
    TEST_ASSERT_EQUAL_INT16(239, lh);
}

static void test_to_local_allows_points_outside_the_panel(void)
{
    compute(2);
    int16_t lx, ly, lw, lh;
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 0, -5, 500, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(-5, lx);
    TEST_ASSERT_EQUAL_INT16(259, ly);
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 1, -5, 500, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(324, lx);
    TEST_ASSERT_EQUAL_INT16(-262, ly);
}

static void test_to_local_rejects_players_not_in_the_layout(void)
{
    compute(3);
    int16_t lx = 7, ly = 7, lw = 7, lh = 7;
    TEST_ASSERT_FALSE(slate_layout_to_local(&L, 3, 10, 10, &lx, &ly, &lw, &lh));
    TEST_ASSERT_FALSE(slate_layout_to_local(&L, 9, 10, 10, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(7, lx);
    TEST_ASSERT_EQUAL_INT16(7, lw);
}

// ---- panel placement ----

static slate_placement_t place(uint8_t n, uint8_t player, uint8_t icons)
{
    slate_placement_t pl;
    compute(n);
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, player, icons, &pl));
    return pl;
}

static void test_icons_go_right_where_the_hub_covers_the_top_left_4p(void)
{
    const slate_icon_side_t want[4] = { SLATE_ICONS_LEFT, SLATE_ICONS_RIGHT,
                                        SLATE_ICONS_RIGHT, SLATE_ICONS_LEFT };
    for (uint8_t p = 0; p < 4; p++) {
        // The count of icons changes the stack height, not the side, in the real layouts.
        for (uint8_t n = 1; n <= 3; n++) {
            slate_placement_t pl = place(4, p, n);
            TEST_ASSERT_EQUAL_UINT8(want[p], pl.icon_side);
        }
    }
}

static void test_icons_same_sides_in_3p(void)
{
    const slate_icon_side_t want[3] = { SLATE_ICONS_LEFT, SLATE_ICONS_RIGHT, SLATE_ICONS_RIGHT };
    for (uint8_t p = 0; p < 3; p++) {
        TEST_ASSERT_EQUAL_UINT8(want[p], place(3, p, 3).icon_side);
    }
}

static void test_icons_stay_left_in_2p_and_1p(void)
{
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, place(2, 0, 3).icon_side);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, place(2, 1, 3).icon_side);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, place(1, 0, 3).icon_side);
}

static void test_small_frame_metrics(void)
{
    slate_placement_t pl = place(4, 0, 3);       // P1, icons on the left
    TEST_ASSERT_EQUAL_INT16(239, pl.frame_w);
    TEST_ASSERT_EQUAL_INT16(159, pl.frame_h);
    TEST_ASSERT_EQUAL_INT16(16, pl.icon_w);
    TEST_ASSERT_EQUAL_INT16(18, pl.icon_h);
    TEST_ASSERT_EQUAL_INT16(3, pl.icon_gap);
    expect_rect(&pl.icons, 10, 10, 16, 3 * 18 + 2 * 3);
    TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_CENTER, pl.name_align);
    TEST_ASSERT_EQUAL_INT16(10, pl.name.y);
    TEST_ASSERT_EQUAL_INT16((239 - SLATE_NAME_BOX_W) / 2, pl.name.x);
    TEST_ASSERT_EQUAL_INT16(30, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(30, pl.area_top);
    TEST_ASSERT_EQUAL_INT16(12, pl.hint_inset);
    TEST_ASSERT_EQUAL_INT16(88, pl.damage_px);
}

static void test_mirrored_icons_sit_at_the_right_margin(void)
{
    slate_placement_t pl = place(4, 1, 2);       // P2: icons right
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_RIGHT, pl.icon_side);
    expect_rect(&pl.icons, 239 - 10 - 16, 10, 16, 2 * 18 + 3);
    pl = place(4, 2, 1);                         // P3 (far-left)
    expect_rect(&pl.icons, 239 - 10 - 16, 10, 16, 18);
}

static void test_big_frame_metrics_2p(void)
{
    for (uint8_t p = 0; p < 2; p++) {
        slate_placement_t pl = place(2, p, 2);
        TEST_ASSERT_EQUAL_INT16(320, pl.frame_w);
        TEST_ASSERT_EQUAL_INT16(239, pl.frame_h);
        TEST_ASSERT_EQUAL_INT16(20, pl.icon_w);
        TEST_ASSERT_EQUAL_INT16(22, pl.icon_h);
        TEST_ASSERT_EQUAL_INT16(3, pl.icon_gap);
        expect_rect(&pl.icons, 12, 12, 20, 2 * 22 + 3);
        TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_RIGHT, pl.name_align);
        TEST_ASSERT_EQUAL_INT16(12, pl.name.y);
        TEST_ASSERT_EQUAL_INT16(320 - 12, pl.name.x + pl.name.w);
        TEST_ASSERT_EQUAL_INT16(44, pl.change_top);
        TEST_ASSERT_EQUAL_INT16(40, pl.area_top);
        TEST_ASSERT_EQUAL_INT16(16, pl.hint_inset);
        TEST_ASSERT_EQUAL_INT16(128, pl.damage_px);
    }
}

static void test_one_player_metrics(void)
{
    slate_placement_t pl = place(1, 0, 2);
    TEST_ASSERT_EQUAL_INT16(480, pl.frame_w);
    TEST_ASSERT_EQUAL_INT16(320, pl.frame_h);
    TEST_ASSERT_EQUAL_INT16(22, pl.icon_w);
    TEST_ASSERT_EQUAL_INT16(24, pl.icon_h);
    TEST_ASSERT_EQUAL_INT16(4, pl.icon_gap);
    expect_rect(&pl.icons, 16, 14, 22, 2 * 24 + 4);
    TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_CENTER, pl.name_align);
    TEST_ASSERT_EQUAL_INT16(22, pl.name.y);
    TEST_ASSERT_EQUAL_INT16(62, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(0, pl.area_top);
    TEST_ASSERT_EQUAL_INT16(22, pl.hint_inset);
    TEST_ASSERT_EQUAL_INT16(128, pl.damage_px);
}

static void test_no_icons_gives_an_empty_stack(void)
{
    slate_placement_t pl = place(4, 0, 0);
    TEST_ASSERT_EQUAL_INT16(0, pl.icons.w);
    TEST_ASSERT_EQUAL_INT16(0, pl.icons.h);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, pl.icon_side);
}

static void test_icon_count_above_three_is_treated_as_three(void)
{
    TEST_ASSERT_EQUAL_INT16(3 * 18 + 2 * 3, place(4, 0, 9).icons.h);
}

static void test_no_real_layout_moves_the_name(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        for (uint8_t p = 0; p < n; p++) {
            slate_placement_t pl = place(n, p, 3);
            const int top = (n == 1) ? 22 : (n == 2 ? 12 : 10);
            TEST_ASSERT_EQUAL_INT16(top, pl.name.y);
            TEST_ASSERT_EQUAL_INT16(n == 1 ? 62 : (n == 2 ? 44 : 30), pl.change_top);
        }
    }
}

static void test_a_hub_over_the_name_pushes_the_name_and_damage_area_down(void)
{
    compute(4);
    // Move the hub so it covers the top center of P2's frame (screen y near the top of P2).
    L.hub.x = 241 + 70;
    L.hub.y = 161 + 5;
    L.hub.w = 84;
    L.hub.h = 44;
    slate_placement_t pl;
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 1, 1, &pl));
    // Hub in P2's frame spans y 5..49; the name moves to 49 + 2.
    TEST_ASSERT_EQUAL_INT16(51, pl.name.y);
    TEST_ASSERT_EQUAL_INT16(30 + 41, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(30 + 41, pl.area_top);
    // The hub is clear of the icons here, so they stay on the left.
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, pl.icon_side);
}

static void test_hub_rect_is_mapped_into_a_rotated_frame(void)
{
    compute(4);
    // Same trick for P3 (180 degrees): a hub near the panel's bottom center is at the top of its frame.
    L.hub.x = 70;
    L.hub.y = 159 - 5 - 44;
    L.hub.w = 84;
    L.hub.h = 44;
    slate_placement_t pl;
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 2, 1, &pl));
    TEST_ASSERT_EQUAL_INT16(51, pl.name.y);
}

static void test_placement_without_a_hub_and_for_missing_players(void)
{
    compute(4);
    L.hub_valid = false;
    slate_placement_t pl;
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 0, 3, &pl));
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, pl.icon_side);
    compute(3);
    TEST_ASSERT_FALSE(slate_layout_panel_placement(&L, 3, 1, &pl));
    TEST_ASSERT_FALSE(slate_layout_panel_placement(&L, 200, 1, &pl));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rejects_bad_player_counts);
    RUN_TEST(test_one_player);
    RUN_TEST(test_two_players);
    RUN_TEST(test_four_players);
    RUN_TEST(test_three_players_use_the_4p_board_with_an_empty_seat);
    RUN_TEST(test_rotations_are_only_0_or_180);
    RUN_TEST(test_panels_stay_on_the_board_and_do_not_overlap);
    RUN_TEST(test_hit_finds_players);
    RUN_TEST(test_hit_misses_seams_hub_and_outside);
    RUN_TEST(test_hit_two_players);
    RUN_TEST(test_hit_one_player_menu_button);
    RUN_TEST(test_hit_three_players_empty_seat_is_not_a_target);
    RUN_TEST(test_hub_opener_4p_far_third_is_the_far_side);
    RUN_TEST(test_hub_opener_4p_middle_and_near_side_are_near);
    RUN_TEST(test_hub_opener_outside_the_hub_is_the_panel_under_the_point);
    RUN_TEST(test_hub_opener_on_the_seams_inside_the_hub_follows_the_rule);
    RUN_TEST(test_hub_opener_two_players);
    RUN_TEST(test_hub_opener_three_players_empty_far_right_uses_the_nearest_panel);
    RUN_TEST(test_hub_opener_empty_seat_fallback_measures_distance_on_every_side);
    RUN_TEST(test_hub_opener_one_player_has_no_hub);
    RUN_TEST(test_to_local_upright_panel);
    RUN_TEST(test_to_local_rotated_panel);
    RUN_TEST(test_to_local_allows_points_outside_the_panel);
    RUN_TEST(test_to_local_rejects_players_not_in_the_layout);
    RUN_TEST(test_icons_go_right_where_the_hub_covers_the_top_left_4p);
    RUN_TEST(test_icons_same_sides_in_3p);
    RUN_TEST(test_icons_stay_left_in_2p_and_1p);
    RUN_TEST(test_small_frame_metrics);
    RUN_TEST(test_mirrored_icons_sit_at_the_right_margin);
    RUN_TEST(test_big_frame_metrics_2p);
    RUN_TEST(test_one_player_metrics);
    RUN_TEST(test_no_icons_gives_an_empty_stack);
    RUN_TEST(test_icon_count_above_three_is_treated_as_three);
    RUN_TEST(test_no_real_layout_moves_the_name);
    RUN_TEST(test_a_hub_over_the_name_pushes_the_name_and_damage_area_down);
    RUN_TEST(test_hub_rect_is_mapped_into_a_rotated_frame);
    RUN_TEST(test_placement_without_a_hub_and_for_missing_players);
    return UNITY_END();
}
