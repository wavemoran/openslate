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

// Hub is x 198..281, y 138..181; center x is 240. Every hub point is a near seat.
static void test_hub_opener_4p_always_faces_the_near_seats(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 198, 138));   // top-left corner
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 239, 160));   // center, left of 240
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 198, 181));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 240, 138));   // top edge, right half
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 240, 160));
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

static void test_hub_opener_on_the_seams_inside_the_hub_is_near(void)
{
    compute(4);
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 239, 145));   // vertical seam
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 240, 145));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 215, 159));   // horizontal seam
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 265, 160));
}

static void test_hub_opener_two_players(void)
{
    compute(2);   // hub y 218..261; P1 is the near (bottom) seat
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 218));
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 200, 239));   // seam, right of center
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 261));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 160, 100));   // outside the hub
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 300));
}

static void test_hub_opener_three_players(void)
{
    compute(3);
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 200, 140));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 280, 140));
    TEST_ASSERT_EQUAL_INT(-1, slate_layout_hub_opener(&L, 350, 50));   // empty seat outside the hub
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
        TEST_ASSERT_EQUAL_INT16(28, pl.icon_w);
        TEST_ASSERT_EQUAL_INT16(32, pl.icon_h);
        TEST_ASSERT_EQUAL_INT16(3, pl.icon_gap);
        expect_rect(&pl.icons, 6, 12, 28, 2 * 32 + 3);
        TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_RIGHT, pl.name_align);
        TEST_ASSERT_EQUAL_INT16(12, pl.name.y);
        TEST_ASSERT_EQUAL_INT16(320 - 12, pl.name.x + pl.name.w);
        TEST_ASSERT_EQUAL_INT16(52, pl.change_top);
        TEST_ASSERT_EQUAL_INT16(65, pl.area_top);
        TEST_ASSERT_EQUAL_INT16(16, pl.hint_inset);
        TEST_ASSERT_EQUAL_INT16(200, pl.damage_px);
    }
}

static void test_one_player_metrics(void)
{
    slate_placement_t pl = place(1, 0, 2);
    TEST_ASSERT_EQUAL_INT16(480, pl.frame_w);
    TEST_ASSERT_EQUAL_INT16(320, pl.frame_h);
    TEST_ASSERT_EQUAL_INT16(40, pl.icon_w);
    TEST_ASSERT_EQUAL_INT16(45, pl.icon_h);
    TEST_ASSERT_EQUAL_INT16(4, pl.icon_gap);
    expect_rect(&pl.icons, 16, 14, 40, 2 * 45 + 4);
    TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_CENTER, pl.name_align);
    TEST_ASSERT_EQUAL_INT16(22, pl.name.y);
    TEST_ASSERT_EQUAL_INT16(62, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(37, pl.area_top);
    TEST_ASSERT_EQUAL_INT16(22, pl.hint_inset);
    TEST_ASSERT_EQUAL_INT16(236, pl.damage_px);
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
            TEST_ASSERT_EQUAL_INT16(n == 1 ? 62 : (n == 2 ? 52 : 30), pl.change_top);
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

// ---- name fitting ----

static slate_name_fit_t fit_of(uint8_t n, uint8_t player, uint8_t icons, int16_t battery_w, int16_t w_big,
                               int16_t w_mid, int16_t w17, int16_t w13)
{
    slate_name_fit_t f;
    compute(n);
    TEST_ASSERT_TRUE(slate_layout_name_fit(&L, player, icons, battery_w, w_big, w_mid, w17, w13, &f));
    return f;
}

static void test_name_size_goes_big_then_17_then_13_then_cut(void)
{
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_BIG, slate_name_size(100, 100, 95, 90, 70));
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_MID, slate_name_size(99, 100, 95, 90, 70));
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, slate_name_size(94, 100, 95, 90, 70));
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, slate_name_size(100, 0, 0, 100, 70));   // no larger sizes
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_BIG, slate_name_size(100, 100, 0, 90, 70)); // 2P: no middle size
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, slate_name_size(99, 100, 0, 90, 70));
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_13, slate_name_size(99, 0, 0, 100, 99));
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_13_CUT, slate_name_size(98, 0, 0, 100, 99));
}

static void test_name_keep_counts_characters_with_the_ellipsis(void)
{
    const int16_t kept[5] = { 0, 10, 20, 30, 40 };
    TEST_ASSERT_EQUAL_UINT8(3, slate_name_keep(kept, 4, 12, 42));    // 30 + 12
    TEST_ASSERT_EQUAL_UINT8(2, slate_name_keep(kept, 4, 12, 41));
    TEST_ASSERT_EQUAL_UINT8(0, slate_name_keep(kept, 4, 12, 21));    // one character plus the ellipsis is 22
    TEST_ASSERT_EQUAL_UINT8(1, slate_name_keep(kept, 4, 12, 22));
    TEST_ASSERT_EQUAL_UINT8(4, slate_name_keep(kept, 4, 0, 40));
}

static void test_name_room_4p_is_symmetric_and_clear_of_the_hub_and_icons(void)
{
    for (uint8_t n = 3; n <= 4; n++) {
        for (uint8_t p = 0; p < n; p++) {
            slate_name_fit_t f = fit_of(n, p, 3, 0, 0, 0, 10, 10);
            TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_CENTER, f.align);
            TEST_ASSERT_FALSE(f.below_hub);
            TEST_ASSERT_EQUAL_INT16(10, f.box.y);
            TEST_ASSERT_EQUAL_INT16(22, f.box.h);
            // Centered on the frame's center (119).
            TEST_ASSERT_EQUAL_INT16(119, f.box.x + f.box.w / 2);
            TEST_ASSERT_TRUE(f.box.x >= 8 && f.box.x + f.box.w <= 239 - 8);
            TEST_ASSERT_EQUAL_INT16(f.box.w, f.avail_w);
        }
    }
    // P1: the hub starts at x 198 in its frame (right limit 190), icons on the left end at 26 (34).
    slate_name_fit_t f = fit_of(4, 0, 3, 0, 0, 0, 10, 10);
    TEST_ASSERT_EQUAL_INT16(142, f.box.w);
    // P2: the hub ends at x 41 in its frame (left limit 49), icons mirrored to the right.
    f = fit_of(4, 1, 3, 0, 0, 0, 10, 10);
    TEST_ASSERT_EQUAL_INT16(140, f.box.w);
    TEST_ASSERT_EQUAL_INT16(49, f.box.x);
    f = fit_of(4, 2, 3, 0, 0, 0, 10, 10);    // far-left, turned: the same as P2
    TEST_ASSERT_EQUAL_INT16(140, f.box.w);
}

static void test_name_sizes_in_4p_for_the_test_names(void)
{
    // 140 px room: 17 px up to 140, then 13 px, then cut.
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, fit_of(4, 1, 1, 0, 0, 0, 140, 110).size);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_13, fit_of(4, 1, 1, 0, 0, 0, 141, 140).size);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_13_CUT, fit_of(4, 1, 1, 0, 0, 0, 250, 141).size);
}

static void test_name_room_without_icons_is_limited_by_the_hub_only(void)
{
    slate_name_fit_t f = fit_of(4, 0, 0, 0, 0, 0, 10, 10);
    TEST_ASSERT_EQUAL_INT16(2 * (119 - 8) < 2 * (190 - 119) ? 2 * (119 - 8) : 2 * (190 - 119), f.box.w);
}

static void test_name_room_1p_keeps_clear_of_icons_and_the_battery(void)
{
    slate_name_fit_t f = fit_of(1, 0, 3, 0, 0, 0, 10, 10);
    TEST_ASSERT_EQUAL_INT16(240, f.box.x + f.box.w / 2);
    TEST_ASSERT_EQUAL_INT16(22, f.box.y);
    TEST_ASSERT_EQUAL_INT16(2 * (240 - (16 + 40 + 8)), f.box.w);     // the icons end at 56
    f = fit_of(1, 0, 0, 0, 0, 0, 10, 10);                               // no icons: the panel edge
    TEST_ASSERT_EQUAL_INT16(2 * (240 - 8), f.box.w);
    f = fit_of(1, 0, 3, 60, 0, 0, 10, 10);                              // a 60 px battery: ends at 464 - 60 - 8
    TEST_ASSERT_EQUAL_INT16(2 * (396 - 240), f.box.w);
    TEST_ASSERT_EQUAL_INT16(396 - 240, f.box.x + f.box.w - 240);
    f = fit_of(1, 0, 0, 59, 220, 0, 200, 100);                          // a larger size first
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_BIG, f.size);
    f = fit_of(1, 0, 0, 59, 400, 300, 200, 100);                     // the room is 314: the middle size
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_MID, f.size);
    f = fit_of(1, 0, 0, 59, 400, 315, 200, 100);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, f.size);
}

static void test_name_2p_beside_the_hub_with_8px_to_spare(void)
{
    for (uint8_t p = 0; p < 2; p++) {
        // The hub ends at x 202 in both frames; the name ends at 308.
        slate_name_fit_t f = fit_of(2, p, 3, 0, 0, 0, 98, 60);
        TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_RIGHT, f.align);
        TEST_ASSERT_FALSE(f.below_hub);
        TEST_ASSERT_EQUAL_INT16(12, f.box.y);
        TEST_ASSERT_EQUAL_INT16(210, f.box.x);
        TEST_ASSERT_EQUAL_INT16(98, f.box.w);
        TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, f.size);
        f = fit_of(2, p, 3, 0, 0, 0, 99, 60);
        TEST_ASSERT_TRUE(f.below_hub);
    }
}

static void test_name_2p_below_the_hub_edge_then_13_then_cut(void)
{
    // Hub bottom in the frame: 218 + 44 - 241 = 21, so the row starts 8 px lower (the change starts at 52).
    slate_name_fit_t f = fit_of(2, 0, 3, 0, 0, 0, 266, 200);
    TEST_ASSERT_TRUE(f.below_hub);
    TEST_ASSERT_EQUAL_INT16(29, f.box.y);
    TEST_ASSERT_TRUE(f.box.y + f.box.h <= 52);
    TEST_ASSERT_EQUAL_INT16(42, f.box.x);           // clear of the icons (end at 34) by 8
    TEST_ASSERT_EQUAL_INT16(266, f.box.w);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, f.size);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_13, fit_of(2, 0, 3, 0, 0, 0, 267, 266).size);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_13_CUT, fit_of(2, 1, 3, 0, 0, 0, 400, 267).size);
    f = fit_of(2, 1, 0, 0, 0, 0, 400, 100);             // no icons: the edge clearance only
    TEST_ASSERT_EQUAL_INT16(8, f.box.x);
    TEST_ASSERT_EQUAL_INT16(300, f.box.w);
}

static void test_name_2p_prefers_below_the_hub_over_a_smaller_size_beside_it(void)
{
    // The 22 px size (w_big) beside the hub needs 98 px; with 99 the row moves down instead of shrinking.
    slate_name_fit_t f = fit_of(2, 0, 3, 0, 98, 0, 80, 60);
    TEST_ASSERT_FALSE(f.below_hub);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_BIG, f.size);
    f = fit_of(2, 0, 3, 0, 99, 0, 80, 60);
    TEST_ASSERT_TRUE(f.below_hub);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_BIG, f.size);
    f = fit_of(2, 1, 3, 0, 267, 0, 200, 60);            // only too wide for the room below: 17 px there
    TEST_ASSERT_TRUE(f.below_hub);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, f.size);
}

// ---- 2P "same way": P2 upright for P1 ----

static void compute_same(void)
{
    TEST_ASSERT_TRUE(slate_layout_compute_facing(&L, 2, true));
}

static void test_same_way_turns_only_the_far_panel_upright(void)
{
    slate_layout_t opposite;
    compute(2);
    opposite = L;
    compute_same();
    expect_panel(0, 0, 241, 320, 239, 0);
    expect_panel(1, 0, 0, 320, 239, 0);             // upright, same rectangle
    expect_rect(&L.hub, 118, 218, 84, 44);
    // Everything else is the same as the opposite layout.
    opposite.panel[1].rotation = 0;
    TEST_ASSERT_EQUAL_MEMORY(&opposite, &L, sizeof(L));
    // Opposite (false) is slate_layout_compute, and the other counts ignore the flag.
    slate_layout_t a, b;
    TEST_ASSERT_TRUE(slate_layout_compute_facing(&a, 2, false));
    compute(2);
    TEST_ASSERT_EQUAL_MEMORY(&L, &a, sizeof(L));
    for (uint8_t n = 1; n <= 4; n++) {
        if (n == 2) {
            continue;
        }
        TEST_ASSERT_TRUE(slate_layout_compute_facing(&a, n, true));
        TEST_ASSERT_TRUE(slate_layout_compute_facing(&b, n, false));
        TEST_ASSERT_EQUAL_MEMORY(&b, &a, sizeof(a));
    }
    TEST_ASSERT_FALSE(slate_layout_compute_facing(&a, 5, true));
}

// P2's frame is the screen: left is left, +x is right, +y is down.
static void test_same_way_p2_local_frame_is_the_screen(void)
{
    compute_same();
    int16_t lx, ly, lw, lh;
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 1, 10, 20, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(10, lx);
    TEST_ASSERT_EQUAL_INT16(20, ly);
    TEST_ASSERT_EQUAL_INT16(320, lw);
    TEST_ASSERT_EQUAL_INT16(239, lh);
    // The opposite layout turns it: the same screen point is 309, 218 in P2's own frame.
    compute(2);
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 1, 10, 20, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(309, lx);
    TEST_ASSERT_EQUAL_INT16(218, ly);
}

// Taps and holds on the left half are -, on the right half +, seen from P1: the screen's left half of
// the top panel is P2's left half, so its local x is the screen x.
static void test_same_way_p2_halves_follow_the_screen(void)
{
    compute_same();
    int16_t lx, ly, lw, lh;
    slate_layout_to_local(&L, 1, 60, 100, &lx, &ly, &lw, &lh);
    TEST_ASSERT_TRUE(lx < lw / 2);               // the minus half
    slate_layout_to_local(&L, 1, 260, 100, &lx, &ly, &lw, &lh);
    TEST_ASSERT_TRUE(lx >= lw / 2);              // the plus half
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hit(&L, 260, 100));
    TEST_ASSERT_EQUAL_INT(1, slate_layout_hub_opener(&L, 60, 100));   // outside the hub: the panel
    TEST_ASSERT_EQUAL_INT(0, slate_layout_hub_opener(&L, 160, 230));  // inside the hub: P1
}

static void test_same_way_p2_placement_has_the_hub_at_the_bottom(void)
{
    compute_same();
    slate_placement_t pl;
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 1, 3, &pl));
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICONS_LEFT, pl.icon_side);
    expect_rect(&pl.icons, 6, 12, 28, 3 * 32 + 2 * 3);
    TEST_ASSERT_EQUAL_UINT8(SLATE_NAME_RIGHT, pl.name_align);
    TEST_ASSERT_EQUAL_INT16(12, pl.name.y);                // the top row: nothing moves it
    TEST_ASSERT_EQUAL_INT16(37, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(60, pl.area_top);
    TEST_ASSERT_EQUAL_INT16(218, pl.area_bottom);          // the hub's top in P2's frame
    TEST_ASSERT_EQUAL_INT16(200, pl.damage_px);
    TEST_ASSERT_EQUAL_INT16(16, pl.hint_inset);
    // 8 px between the area and the hub for the 138 px tall digits (200 px font): 10 px each side.
    TEST_ASSERT_TRUE((pl.area_top + pl.area_bottom) / 2 + 69 <= 218 - 8);
    // The near seat and the opposite layout keep the hub at the top.
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 0, 3, &pl));
    TEST_ASSERT_EQUAL_INT16(52, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(239, pl.area_bottom);
    compute(2);
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 1, 3, &pl));
    TEST_ASSERT_EQUAL_INT16(52, pl.change_top);
    TEST_ASSERT_EQUAL_INT16(239, pl.area_bottom);
}

// The limit under the number for the line of an ambiguous number: the screen edge less 8, the 1P pill
// (272) less 3, and in P2's upright frame the hub (218) less 3.
static void test_underline_limit_follows_what_lies_below_the_number(void)
{
    TEST_ASSERT_EQUAL_INT16(269, place(1, 0, 2).underline_limit);
    TEST_ASSERT_EQUAL_INT16(231, place(2, 0, 2).underline_limit);
    TEST_ASSERT_EQUAL_INT16(231, place(2, 1, 2).underline_limit);
    TEST_ASSERT_EQUAL_INT16(159 - 8, place(3, 0, 2).underline_limit);
    TEST_ASSERT_EQUAL_INT16(159 - 8, place(4, 3, 2).underline_limit);
    compute_same();
    slate_placement_t pl;
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 1, 2, &pl));
    TEST_ASSERT_EQUAL_INT16(215, pl.underline_limit);
    TEST_ASSERT_TRUE(slate_layout_panel_placement(&L, 0, 2, &pl));
    TEST_ASSERT_EQUAL_INT16(231, pl.underline_limit);
}

static void test_area_bottom_is_the_frame_bottom_everywhere_else(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        for (uint8_t p = 0; p < n; p++) {
            slate_placement_t pl = place(n, p, 2);
            TEST_ASSERT_EQUAL_INT16(pl.frame_h, pl.area_bottom);
        }
    }
}

static void test_name_same_way_p2_stays_in_the_top_row_at_the_largest_size(void)
{
    compute_same();
    slate_name_fit_t f;
    // 3 icons end at x 34; the room is 42..308 = 266 and the name never moves below the hub.
    TEST_ASSERT_TRUE(slate_layout_name_fit(&L, 1, 3, 0, 266, 0, 200, 100, &f));
    TEST_ASSERT_FALSE(f.below_hub);
    TEST_ASSERT_EQUAL_INT16(12, f.box.y);
    TEST_ASSERT_EQUAL_INT16(42, f.box.x);
    TEST_ASSERT_EQUAL_INT16(266, f.box.w);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_BIG, f.size);
    TEST_ASSERT_TRUE(slate_layout_name_fit(&L, 1, 3, 0, 267, 0, 200, 100, &f));
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, f.size);
    TEST_ASSERT_FALSE(f.below_hub);
    slate_rect_t h = slate_layout_name_hit(&f, 100);
    TEST_ASSERT_EQUAL_INT16(1, h.y);                      // 12 + 11 - 22: 44 px tall around the row, inside the frame
}

static void test_name_2p_without_a_hub_stays_at_the_top(void)
{
    compute(2);
    L.hub_valid = false;
    slate_name_fit_t f;
    TEST_ASSERT_TRUE(slate_layout_name_fit(&L, 0, 3, 0, 0, 0, 260, 10, &f));
    TEST_ASSERT_FALSE(f.below_hub);
    TEST_ASSERT_EQUAL_INT16(12, f.box.y);
    TEST_ASSERT_EQUAL_INT(SLATE_NAME_SIZE_17, f.size);
}

static void test_name_fit_rejects_missing_players(void)
{
    compute(3);
    slate_name_fit_t f;
    TEST_ASSERT_FALSE(slate_layout_name_fit(&L, 3, 1, 0, 0, 0, 10, 10, &f));
}

static void test_name_hit_follows_the_text_and_is_44_tall(void)
{
    slate_name_fit_t f = fit_of(4, 1, 1, 0, 0, 0, 10, 10);
    slate_rect_t h = slate_layout_name_hit(&f, 100);
    TEST_ASSERT_EQUAL_INT16(116, h.w);
    TEST_ASSERT_EQUAL_INT16(119 - 58, h.x);
    TEST_ASSERT_EQUAL_INT16(44, h.h);
    TEST_ASSERT_EQUAL_INT16(0, h.y);                  // 10 + 11 - 22 is above the frame
    h = slate_layout_name_hit(&f, 10);                // short names still get 44 px
    TEST_ASSERT_EQUAL_INT16(44, h.w);
    f = fit_of(2, 0, 3, 0, 0, 0, 90, 10);                // right aligned: ends 8 px past the text
    h = slate_layout_name_hit(&f, 90);
    TEST_ASSERT_EQUAL_INT16(308 + 8, h.x + h.w);
    TEST_ASSERT_EQUAL_INT16(106, h.w);
    TEST_ASSERT_EQUAL_INT16(1, h.y);
    f = fit_of(2, 0, 3, 0, 0, 0, 200, 10);               // below the hub
    h = slate_layout_name_hit(&f, 200);
    TEST_ASSERT_EQUAL_INT16(18, h.y);
}

static void test_a_hold_on_the_name_spot_opens_the_card_only_with_names_off(void)
{
    const slate_rect_t spot = { 50, 0, 100, 44 };
    TEST_ASSERT_TRUE(slate_layout_hold_opens_card(false, true, 50, 0, &spot));
    TEST_ASSERT_TRUE(slate_layout_hold_opens_card(false, true, 149, 43, &spot));
    TEST_ASSERT_FALSE(slate_layout_hold_opens_card(true, true, 100, 20, &spot));     // names on: the name opens it
    TEST_ASSERT_FALSE(slate_layout_hold_opens_card(false, false, 100, 20, &spot));   // a tap counts
    TEST_ASSERT_FALSE(slate_layout_hold_opens_card(false, true, 49, 20, &spot));
    TEST_ASSERT_FALSE(slate_layout_hold_opens_card(false, true, 150, 20, &spot));
    TEST_ASSERT_FALSE(slate_layout_hold_opens_card(false, true, 100, 44, &spot));
    TEST_ASSERT_FALSE(slate_layout_hold_opens_card(false, true, 100, -1, &spot));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rejects_bad_player_counts);
    RUN_TEST(test_one_player);
    RUN_TEST(test_two_players);
    RUN_TEST(test_same_way_turns_only_the_far_panel_upright);
    RUN_TEST(test_same_way_p2_local_frame_is_the_screen);
    RUN_TEST(test_same_way_p2_halves_follow_the_screen);
    RUN_TEST(test_same_way_p2_placement_has_the_hub_at_the_bottom);
    RUN_TEST(test_area_bottom_is_the_frame_bottom_everywhere_else);
    RUN_TEST(test_underline_limit_follows_what_lies_below_the_number);
    RUN_TEST(test_name_same_way_p2_stays_in_the_top_row_at_the_largest_size);
    RUN_TEST(test_four_players);
    RUN_TEST(test_three_players_use_the_4p_board_with_an_empty_seat);
    RUN_TEST(test_rotations_are_only_0_or_180);
    RUN_TEST(test_panels_stay_on_the_board_and_do_not_overlap);
    RUN_TEST(test_hit_finds_players);
    RUN_TEST(test_hit_misses_seams_hub_and_outside);
    RUN_TEST(test_hit_two_players);
    RUN_TEST(test_hit_one_player_menu_button);
    RUN_TEST(test_hit_three_players_empty_seat_is_not_a_target);
    RUN_TEST(test_hub_opener_4p_always_faces_the_near_seats);
    RUN_TEST(test_hub_opener_outside_the_hub_is_the_panel_under_the_point);
    RUN_TEST(test_hub_opener_on_the_seams_inside_the_hub_is_near);
    RUN_TEST(test_hub_opener_two_players);
    RUN_TEST(test_hub_opener_three_players);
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
    RUN_TEST(test_name_size_goes_big_then_17_then_13_then_cut);
    RUN_TEST(test_name_keep_counts_characters_with_the_ellipsis);
    RUN_TEST(test_name_room_4p_is_symmetric_and_clear_of_the_hub_and_icons);
    RUN_TEST(test_name_sizes_in_4p_for_the_test_names);
    RUN_TEST(test_name_room_without_icons_is_limited_by_the_hub_only);
    RUN_TEST(test_name_room_1p_keeps_clear_of_icons_and_the_battery);
    RUN_TEST(test_name_2p_beside_the_hub_with_8px_to_spare);
    RUN_TEST(test_name_2p_below_the_hub_edge_then_13_then_cut);
    RUN_TEST(test_name_2p_prefers_below_the_hub_over_a_smaller_size_beside_it);
    RUN_TEST(test_name_2p_without_a_hub_stays_at_the_top);
    RUN_TEST(test_name_fit_rejects_missing_players);
    RUN_TEST(test_name_hit_follows_the_text_and_is_44_tall);
    RUN_TEST(test_a_hold_on_the_name_spot_opens_the_card_only_with_names_off);
    return UNITY_END();
}
