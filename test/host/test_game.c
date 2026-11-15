#include "slate_game.h"
#include "unity.h"

static slate_game_t game;

void setUp(void) { slate_game_new(&game, 4, 40); }
void tearDown(void) {}

static void test_new_validates_arguments(void)
{
    slate_game_t g = game;
    TEST_ASSERT_FALSE(slate_game_new(&g, 0, 20));
    TEST_ASSERT_FALSE(slate_game_new(&g, 5, 20));
    TEST_ASSERT_FALSE(slate_game_new(&g, 2, 0));
    TEST_ASSERT_FALSE(slate_game_new(&g, 2, 1000));
    TEST_ASSERT_EQUAL_MEMORY(&game, &g, sizeof(g));
    TEST_ASSERT_TRUE(slate_game_new(&g, 1, SLATE_STARTING_LIFE_MIN));
    TEST_ASSERT_TRUE(slate_game_new(&g, 3, SLATE_STARTING_LIFE_MAX));
}

static void test_new_sets_life_and_zeroes_the_rest(void)
{
    TEST_ASSERT_EQUAL_UINT8(4, game.player_count);
    for (int p = 0; p < 4; p++) {
        TEST_ASSERT_EQUAL_INT16(40, game.life[p]);
        TEST_ASSERT_EQUAL_UINT8(0, game.poison[p]);
    }
    slate_game_new(&game, 2, 20);
    TEST_ASSERT_EQUAL_INT16(0, game.life[2]);
    TEST_ASSERT_TRUE(slate_game_is_valid(&game));
}

static void test_adjust_returns_applied_delta(void)
{
    TEST_ASSERT_EQUAL_INT16(-3, slate_game_adjust(&game, 1, -3));
    TEST_ASSERT_EQUAL_INT16(37, game.life[1]);
    TEST_ASSERT_EQUAL_INT16(5, slate_game_adjust(&game, 1, 5));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&game, 1, 0));
}

static void test_adjust_clamps_to_range(void)
{
    TEST_ASSERT_EQUAL_INT16(-1039, slate_game_adjust(&game, 0, -5000));
    TEST_ASSERT_EQUAL_INT16(SLATE_LIFE_MIN, game.life[0]);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&game, 0, -1));
    TEST_ASSERT_EQUAL_INT16(SLATE_LIFE_MAX - SLATE_LIFE_MIN, slate_game_adjust(&game, 0, 20000));
    TEST_ASSERT_EQUAL_INT16(SLATE_LIFE_MAX, game.life[0]);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&game, 0, 1));
}

static void test_adjust_rejects_player_not_in_game(void)
{
    slate_game_new(&game, 2, 20);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&game, 2, 5));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust(&game, 200, 5));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_poison(&game, 2, 1));
    TEST_ASSERT_EQUAL_INT16(0, game.life[2]);
}

static void test_poison_adjust_and_clamp(void)
{
    TEST_ASSERT_EQUAL_INT16(3, slate_game_adjust_poison(&game, 2, 3));
    TEST_ASSERT_EQUAL_UINT8(3, game.poison[2]);
    TEST_ASSERT_EQUAL_INT16(-3, slate_game_adjust_poison(&game, 2, -10));
    TEST_ASSERT_EQUAL_UINT8(0, game.poison[2]);
    TEST_ASSERT_EQUAL_INT16(SLATE_POISON_MAX, slate_game_adjust_poison(&game, 2, 500));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_poison(&game, 2, 1));
}

static void test_commander_damage_also_costs_life(void)
{
    TEST_ASSERT_EQUAL_INT16(5, slate_game_adjust_commander(&game, 0, 2, 5));
    TEST_ASSERT_EQUAL_UINT8(5, game.cmd[0][2]);
    TEST_ASSERT_EQUAL_INT16(35, game.life[0]);
    TEST_ASSERT_EQUAL_UINT8(0, game.cmd[2][0]);
    // A correction gives the life back.
    TEST_ASSERT_EQUAL_INT16(-2, slate_game_adjust_commander(&game, 0, 2, -2));
    TEST_ASSERT_EQUAL_INT16(37, game.life[0]);
}

static void test_commander_damage_clamps_and_validates(void)
{
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_commander(&game, 0, 0, 3));   // self
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_commander(&game, 4, 1, 3));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_commander(&game, 1, 4, 3));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_commander(&game, 1, 2, 0));
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_commander(&game, 1, 2, -4));  // already 0
    TEST_ASSERT_EQUAL_INT16(SLATE_COMMANDER_MAX, slate_game_adjust_commander(&game, 1, 2, 1000));
    TEST_ASSERT_EQUAL_INT16(40 - SLATE_COMMANDER_MAX, game.life[1]);
    TEST_ASSERT_EQUAL_INT16(0, slate_game_adjust_commander(&game, 1, 2, 1));
    TEST_ASSERT_EQUAL_INT16(40 - SLATE_COMMANDER_MAX, game.life[1]);
}

static void test_restart_keeps_setup(void)
{
    slate_game_adjust(&game, 0, -7);
    slate_game_adjust_poison(&game, 1, 4);
    slate_game_adjust_commander(&game, 2, 3, 6);
    slate_game_restart(&game);
    slate_game_t fresh;
    slate_game_new(&fresh, 4, 40);
    TEST_ASSERT_EQUAL_MEMORY(&fresh, &game, sizeof(game));
}

static void test_elimination_reasons(void)
{
    TEST_ASSERT_EQUAL(SLATE_ELIM_NONE, slate_game_elimination(&game, 0));
    TEST_ASSERT_FALSE(slate_game_eliminated(&game, 0));
    slate_game_adjust(&game, 0, -39);
    TEST_ASSERT_EQUAL(SLATE_ELIM_NONE, slate_game_elimination(&game, 0));   // 1 life
    slate_game_adjust(&game, 0, -1);
    TEST_ASSERT_EQUAL(SLATE_ELIM_LIFE, slate_game_elimination(&game, 0));
    TEST_ASSERT_TRUE(slate_game_eliminated(&game, 0));

    slate_game_adjust_poison(&game, 1, 9);
    TEST_ASSERT_FALSE(slate_game_eliminated(&game, 1));
    slate_game_adjust_poison(&game, 1, 1);
    TEST_ASSERT_EQUAL(SLATE_ELIM_POISON, slate_game_elimination(&game, 1));

    slate_game_adjust_commander(&game, 2, 3, 20);
    TEST_ASSERT_FALSE(slate_game_eliminated(&game, 2));
    slate_game_adjust_commander(&game, 2, 3, 1);
    TEST_ASSERT_EQUAL(SLATE_ELIM_COMMANDER, slate_game_elimination(&game, 2));
    // Split damage from two sources does not add up.
    slate_game_adjust_commander(&game, 3, 0, 15);
    slate_game_adjust_commander(&game, 3, 1, 15);
    TEST_ASSERT_FALSE(slate_game_eliminated(&game, 3));
}

static void test_elimination_ignores_players_not_in_game(void)
{
    slate_game_new(&game, 2, 20);
    TEST_ASSERT_EQUAL(SLATE_ELIM_NONE, slate_game_elimination(&game, 3));
}

static void test_is_valid_accepts_good_state(void)
{
    slate_game_adjust(&game, 0, -1000);
    slate_game_adjust_poison(&game, 1, 99);
    slate_game_adjust_commander(&game, 2, 1, 99);
    TEST_ASSERT_TRUE(slate_game_is_valid(&game));
}

static void test_is_valid_rejects_bad_state(void)
{
    slate_game_t bad = game;
    bad.player_count = 0;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.starting_life = 0;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.life[1] = SLATE_LIFE_MIN - 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.life[1] = SLATE_LIFE_MAX + 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.poison[1] = SLATE_POISON_MAX + 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.cmd[1][2] = SLATE_COMMANDER_MAX + 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.cmd[1][1] = 1;   // damage from yourself
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));

    slate_game_new(&game, 2, 20);
    bad = game; bad.life[3] = 5;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.poison[3] = 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.cmd[0][3] = 1;   // from a player not in the game
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
    bad = game; bad.cmd[3][0] = 1;
    TEST_ASSERT_FALSE(slate_game_is_valid(&bad));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_new_validates_arguments);
    RUN_TEST(test_new_sets_life_and_zeroes_the_rest);
    RUN_TEST(test_adjust_returns_applied_delta);
    RUN_TEST(test_adjust_clamps_to_range);
    RUN_TEST(test_adjust_rejects_player_not_in_game);
    RUN_TEST(test_poison_adjust_and_clamp);
    RUN_TEST(test_commander_damage_also_costs_life);
    RUN_TEST(test_commander_damage_clamps_and_validates);
    RUN_TEST(test_restart_keeps_setup);
    RUN_TEST(test_elimination_reasons);
    RUN_TEST(test_elimination_ignores_players_not_in_game);
    RUN_TEST(test_is_valid_accepts_good_state);
    RUN_TEST(test_is_valid_rejects_bad_state);
    return UNITY_END();
}
