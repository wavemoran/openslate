#include "slate_layout.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static slate_layout_t L;

static void compute(int16_t w, int16_t h, uint8_t n, slate_layout_3p_t v, int16_t gap)
{
    TEST_ASSERT_TRUE(slate_layout_compute(&L, w, h, n, v, gap));
}

static void expect_panel(int i, int x, int y, int w, int h, int rot)
{
    TEST_ASSERT_EQUAL_INT16(x, L.panel[i].x);
    TEST_ASSERT_EQUAL_INT16(y, L.panel[i].y);
    TEST_ASSERT_EQUAL_INT16(w, L.panel[i].w);
    TEST_ASSERT_EQUAL_INT16(h, L.panel[i].h);
    TEST_ASSERT_EQUAL_UINT16(rot, L.panel[i].rotation);
}

static void test_one_player_full_screen(void)
{
    compute(320, 480, 1, SLATE_LAYOUT_3P_TOP_SINGLE, 4);
    TEST_ASSERT_EQUAL_UINT8(1, L.player_count);
    expect_panel(0, 0, 0, 320, 480, 0);
}

static void test_two_players_halves(void)
{
    compute(320, 480, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 4);
    expect_panel(0, 0, 0, 320, 238, 180);
    expect_panel(1, 0, 242, 320, 238, 0);
}

static void test_three_players_top_single(void)
{
    compute(320, 480, 3, SLATE_LAYOUT_3P_TOP_SINGLE, 4);
    expect_panel(0, 0, 0, 320, 238, 180);
    expect_panel(1, 162, 242, 158, 238, 270);
    expect_panel(2, 0, 242, 158, 238, 90);
}

static void test_three_players_bottom_single(void)
{
    compute(320, 480, 3, SLATE_LAYOUT_3P_BOTTOM_SINGLE, 4);
    expect_panel(0, 0, 242, 320, 238, 0);
    expect_panel(1, 0, 0, 158, 238, 90);
    expect_panel(2, 162, 0, 158, 238, 270);
}

static void test_four_players_grid(void)
{
    compute(240, 320, 4, SLATE_LAYOUT_3P_TOP_SINGLE, 0);
    expect_panel(0, 0, 0, 120, 160, 90);
    expect_panel(1, 120, 0, 120, 160, 270);
    expect_panel(2, 120, 160, 120, 160, 270);
    expect_panel(3, 0, 160, 120, 160, 90);
}

static void test_odd_sizes_give_the_extra_pixel_to_the_second_panel(void)
{
    compute(101, 51, 4, SLATE_LAYOUT_3P_TOP_SINGLE, 1);
    expect_panel(0, 0, 0, 50, 25, 90);
    expect_panel(2, 51, 26, 50, 25, 270);
    TEST_ASSERT_EQUAL_INT16(101, L.panel[2].x + L.panel[2].w);
    TEST_ASSERT_EQUAL_INT16(51, L.panel[2].y + L.panel[2].h);
}

static void test_panels_tile_the_screen_without_overlap(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        for (int v = 0; v < SLATE_LAYOUT_3P_COUNT; v++) {
            const int16_t w = 97, h = 131, gap = 3;
            compute(w, h, n, (slate_layout_3p_t)v, gap);
            int covered = 0;
            for (int16_t y = 0; y < h; y++) {
                for (int16_t x = 0; x < w; x++) {
                    int hit = slate_layout_hit(&L, x, y);
                    if (hit >= 0) {
                        covered++;
                        TEST_ASSERT_TRUE(hit < n);
                    }
                }
            }
            int area = 0;
            for (uint8_t i = 0; i < n; i++) {
                area += L.panel[i].w * L.panel[i].h;
            }
            TEST_ASSERT_EQUAL(area, covered);   // hit never double counts, panels don't overlap
        }
    }
}

static void test_compute_rejects_bad_input_and_keeps_layout(void)
{
    compute(320, 480, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 4);
    slate_layout_t before = L;
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 480, 0, SLATE_LAYOUT_3P_TOP_SINGLE, 4));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 480, 5, SLATE_LAYOUT_3P_TOP_SINGLE, 4));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 0, 480, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 4));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 0, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 4));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 480, 2, SLATE_LAYOUT_3P_TOP_SINGLE, -1));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 480, 3, SLATE_LAYOUT_3P_COUNT, 4));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 480, 4, SLATE_LAYOUT_3P_TOP_SINGLE, 400));
    TEST_ASSERT_FALSE(slate_layout_compute(&L, 320, 5, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 5));
    TEST_ASSERT_EQUAL_MEMORY(&before, &L, sizeof(L));
    // An invalid variant doesn't matter for other player counts.
    TEST_ASSERT_TRUE(slate_layout_compute(&L, 320, 480, 2, SLATE_LAYOUT_3P_COUNT, 4));
    // The smallest screen that fits 4 players with a gap.
    TEST_ASSERT_TRUE(slate_layout_compute(&L, 3, 3, 4, SLATE_LAYOUT_3P_TOP_SINGLE, 1));
}

static void test_hit(void)
{
    compute(320, 480, 4, SLATE_LAYOUT_3P_TOP_SINGLE, 4);
    TEST_ASSERT_EQUAL(0, slate_layout_hit(&L, 0, 0));
    TEST_ASSERT_EQUAL(1, slate_layout_hit(&L, 319, 0));
    TEST_ASSERT_EQUAL(2, slate_layout_hit(&L, 319, 479));
    TEST_ASSERT_EQUAL(3, slate_layout_hit(&L, 0, 479));
    TEST_ASSERT_EQUAL(-1, slate_layout_hit(&L, 159, 100));    // column gap
    TEST_ASSERT_EQUAL(-1, slate_layout_hit(&L, 100, 239));    // row gap
    TEST_ASSERT_EQUAL(-1, slate_layout_hit(&L, -1, 0));
    TEST_ASSERT_EQUAL(-1, slate_layout_hit(&L, 320, 0));
    TEST_ASSERT_EQUAL(-1, slate_layout_hit(&L, 0, 480));
}

static void expect_local(uint8_t player, int sx, int sy, int elx, int ely, int elw, int elh)
{
    int16_t lx, ly, lw, lh;
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, player, (int16_t)sx, (int16_t)sy, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(elx, lx);
    TEST_ASSERT_EQUAL_INT16(ely, ly);
    TEST_ASSERT_EQUAL_INT16(elw, lw);
    TEST_ASSERT_EQUAL_INT16(elh, lh);
}

// Panel at (10,20) size 100x60 rotated each way. Local frame: origin top-left
// as the player sees it, "up" for rotation 90 pointing to screen right.
static void test_to_local_for_each_rotation(void)
{
    slate_layout_t layout = { .player_count = 4 };
    const uint16_t rots[4] = { 0, 90, 180, 270 };
    for (int i = 0; i < 4; i++) {
        layout.panel[i].x = 10; layout.panel[i].y = 20;
        layout.panel[i].w = 100; layout.panel[i].h = 60;
        layout.panel[i].rotation = rots[i];
    }
    L = layout;
    // rotation 0: identity
    expect_local(0, 10, 20, 0, 0, 100, 60);
    expect_local(0, 109, 79, 99, 59, 100, 60);
    // rotation 180: both axes flip
    expect_local(2, 10, 20, 99, 59, 100, 60);
    expect_local(2, 109, 79, 0, 0, 100, 60);
    // rotation 90 (seat at the left edge): local x runs down the screen,
    // local y runs toward the screen's left; frame is 60 wide, 100 tall.
    expect_local(1, 10, 79, 59, 99, 60, 100);   // screen bottom-left -> local bottom-right
    expect_local(1, 109, 20, 0, 0, 60, 100);    // screen top-right -> local top-left
    expect_local(1, 109, 79, 59, 0, 60, 100);
    // rotation 270 (right edge): local x runs up the screen, y toward screen right.
    expect_local(3, 109, 20, 59, 99, 60, 100);
    expect_local(3, 10, 79, 0, 0, 60, 100);
    expect_local(3, 10, 20, 59, 0, 60, 100);
}

static void test_to_local_up_points_toward_the_edge_opposite_the_seat(void)
{
    // The left-seat player's "up" is the screen's right: moving right on the
    // screen decreases local y.
    compute(320, 480, 4, SLATE_LAYOUT_3P_TOP_SINGLE, 0);
    int16_t lx, ly, lw, lh, lx2, ly2;
    slate_layout_to_local(&L, 0, 40, 100, &lx, &ly, &lw, &lh);
    slate_layout_to_local(&L, 0, 50, 100, &lx2, &ly2, &lw, &lh);
    TEST_ASSERT_TRUE(ly2 < ly);
    TEST_ASSERT_EQUAL_INT16(lx, lx2);
    // The right-seat player's "up" is the screen's left.
    slate_layout_to_local(&L, 1, 200, 100, &lx, &ly, &lw, &lh);
    slate_layout_to_local(&L, 1, 190, 100, &lx2, &ly2, &lw, &lh);
    TEST_ASSERT_TRUE(ly2 < ly);
    // The top player's "up" is the screen's bottom.
    compute(320, 480, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 0);
    slate_layout_to_local(&L, 0, 100, 50, &lx, &ly, &lw, &lh);
    slate_layout_to_local(&L, 0, 100, 60, &lx2, &ly2, &lw, &lh);
    TEST_ASSERT_TRUE(ly2 < ly);
}

static void test_to_local_corners_land_in_frame_for_real_layouts(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        compute(240, 320, n, SLATE_LAYOUT_3P_TOP_SINGLE, 2);
        for (uint8_t p = 0; p < n; p++) {
            const slate_panel_t *pn = &L.panel[p];
            const int16_t xs[2] = { pn->x, (int16_t)(pn->x + pn->w - 1) };
            const int16_t ys[2] = { pn->y, (int16_t)(pn->y + pn->h - 1) };
            for (int a = 0; a < 2; a++) {
                for (int b = 0; b < 2; b++) {
                    int16_t lx, ly, lw, lh;
                    TEST_ASSERT_TRUE(slate_layout_to_local(&L, p, xs[a], ys[b], &lx, &ly, &lw, &lh));
                    TEST_ASSERT_TRUE(lx >= 0 && lx < lw && ly >= 0 && ly < lh);
                }
            }
        }
    }
}

static void test_to_local_works_outside_the_panel_and_rejects_bad_player(void)
{
    compute(320, 480, 2, SLATE_LAYOUT_3P_TOP_SINGLE, 0);
    int16_t lx, ly, lw, lh;
    TEST_ASSERT_TRUE(slate_layout_to_local(&L, 1, -5, 600, &lx, &ly, &lw, &lh));
    TEST_ASSERT_EQUAL_INT16(-5, lx);
    TEST_ASSERT_FALSE(slate_layout_to_local(&L, 2, 0, 0, &lx, &ly, &lw, &lh));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_one_player_full_screen);
    RUN_TEST(test_two_players_halves);
    RUN_TEST(test_three_players_top_single);
    RUN_TEST(test_three_players_bottom_single);
    RUN_TEST(test_four_players_grid);
    RUN_TEST(test_odd_sizes_give_the_extra_pixel_to_the_second_panel);
    RUN_TEST(test_panels_tile_the_screen_without_overlap);
    RUN_TEST(test_compute_rejects_bad_input_and_keeps_layout);
    RUN_TEST(test_hit);
    RUN_TEST(test_to_local_for_each_rotation);
    RUN_TEST(test_to_local_up_points_toward_the_edge_opposite_the_seat);
    RUN_TEST(test_to_local_corners_land_in_frame_for_real_layouts);
    RUN_TEST(test_to_local_works_outside_the_panel_and_rejects_bad_player);
    return UNITY_END();
}
