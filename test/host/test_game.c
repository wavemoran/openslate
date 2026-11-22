#include <string.h>

#include "slate_game.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_new_starts_every_counter_at_zero(void)
{
    for (uint8_t n = 1; n <= SLATE_MAX_PLAYERS; n++) {
        slate_game_t g;
        memset(&g, 0xAB, sizeof(g));
        TEST_ASSERT_TRUE(slate_game_new(&g, n));
        TEST_ASSERT_EQUAL_UINT8(n, g.player_count);
        for (int i = 0; i < SLATE_MAX_PLAYERS; i++) {
            TEST_ASSERT_EQUAL_UINT8(0, g.damage[i]);
        }
        TEST_ASSERT_TRUE(slate_game_is_valid(&g));
    }
}

static void test_new_rejects_bad_counts_and_leaves_game_untouched(void)
{
    slate_game_t g;
    memset(&g, 0xAB, sizeof(g));
    slate_game_t before = g;
    TEST_ASSERT_FALSE(slate_game_new(&g, 0));
    TEST_ASSERT_FALSE(slate_game_new(&g, SLATE_MAX_PLAYERS + 1));
    TEST_ASSERT_EQUAL_MEMORY(&before, &g, sizeof(g));
}

static void test_adjust_adds_and_subtracts(void)
{
    slate_game_t g;
    slate_game_new(&g, 2);
    TEST_ASSERT_EQUAL_INT16(3, slate_game_adjust(&g, 0, 3));
    TEST_ASSERT_EQUAL_INT16(-1, slate_game_adjust(&g, 0, -1));
    TEST_ASSERT_EQUAL_UINT8(2, g.damage[0]);
    TEST_ASSERT_EQUAL_UINT8(0, g.damage[1]);
}

static void test_adjust_clamps_and_returns_applied_delta(void)
{
    slate_game_t g;
    slate_game_new(&g, 1);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&g, 0, -5));       // already 0
    TEST_ASSERT_EQUAL_UINT8(0, g.damage[0]);
    TEST_ASSERT_EQUAL_INT16(SLATE_DAMAGE_MAX, slate_game_adjust(&g, 0, 500));
    TEST_ASSERT_EQUAL_UINT8(99, g.damage[0]);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&g, 0, 1));        // already 99
    TEST_ASSERT_EQUAL_INT16(-99, slate_game_adjust(&g, 0, -32000));
    TEST_ASSERT_EQUAL_UINT8(0, g.damage[0]);
    slate_game_adjust(&g, 0, 98);
    TEST_ASSERT_EQUAL_INT16(1, slate_game_adjust(&g, 0, 5));        // partial: 98 -> 99
    TEST_ASSERT_EQUAL_INT16(-99, slate_game_adjust(&g, 0, -32768));
}

static void test_adjust_ignores_players_not_in_the_game(void)
{
    slate_game_t g;
    slate_game_new(&g, 3);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&g, 3, 5));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&g, 200, 5));
    TEST_ASSERT_EQUAL_UINT8(0, g.damage[3]);
}

static void test_restart_zeros_damage_and_keeps_count(void)
{
    slate_game_t g;
    slate_game_new(&g, 4);
    for (uint8_t i = 0; i < 4; i++) {
        slate_game_adjust(&g, i, (int16_t)(10 + i));
    }
    slate_game_restart(&g);
    TEST_ASSERT_EQUAL_UINT8(4, g.player_count);
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_UINT8(0, g.damage[i]);
    }
}

static void test_is_valid(void)
{
    slate_game_t g;
    slate_game_new(&g, 2);
    g.damage[0] = SLATE_DAMAGE_MAX;
    TEST_ASSERT_TRUE(slate_game_is_valid(&g));
    g.damage[1] = SLATE_DAMAGE_MAX + 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&g));
    g.damage[1] = 0;
    g.damage[2] = 1;                         // unused seat must stay 0
    TEST_ASSERT_FALSE(slate_game_is_valid(&g));
    g.damage[2] = 0;
    g.player_count = 0;
    TEST_ASSERT_FALSE(slate_game_is_valid(&g));
    g.player_count = SLATE_MAX_PLAYERS + 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&g));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_new_starts_every_counter_at_zero);
    RUN_TEST(test_new_rejects_bad_counts_and_leaves_game_untouched);
    RUN_TEST(test_adjust_adds_and_subtracts);
    RUN_TEST(test_adjust_clamps_and_returns_applied_delta);
    RUN_TEST(test_adjust_ignores_players_not_in_the_game);
    RUN_TEST(test_restart_zeros_damage_and_keeps_count);
    RUN_TEST(test_is_valid);
    return UNITY_END();
}
