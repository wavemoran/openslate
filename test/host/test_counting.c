#include <stdbool.h>

#include "slate_counting.h"
#include "slate_game.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

#define LW 100
#define LH 60

static slate_gesture_event_t ev(slate_gesture_type_t t, int x, int y)
{
    slate_gesture_event_t e = { .type = t, .x = (int16_t)x, .y = (int16_t)y };
    return e;
}

static int16_t delta(slate_count_mode_t m, slate_gesture_event_t e)
{
    return slate_counting_delta(m, &e, LW, LH);
}

static void test_bottom_top_taps_by_half(void)
{
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_TAP, 90, 0)));
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_TAP, 5, 29)));
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_TAP, 5, 30)));
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_TAP, 5, 59)));
}

static void test_left_right_taps_by_half(void)
{
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_LEFT_RIGHT, ev(SLATE_GESTURE_TAP, 0, 5)));
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_LEFT_RIGHT, ev(SLATE_GESTURE_TAP, 49, 5)));
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_LEFT_RIGHT, ev(SLATE_GESTURE_TAP, 50, 5)));
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_LEFT_RIGHT, ev(SLATE_GESTURE_TAP, 99, 59)));
}

static void test_a_hold_is_plus_or_minus_five_by_half(void)
{
    TEST_ASSERT_EQUAL_INT(5, SLATE_HOLD_STEP);
    TEST_ASSERT_EQUAL_INT16(5, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_LONG_PRESS, 5, 5)));
    TEST_ASSERT_EQUAL_INT16(-5, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_LONG_PRESS, 5, 50)));
    TEST_ASSERT_EQUAL_INT16(5, delta(SLATE_COUNT_LEFT_RIGHT, ev(SLATE_GESTURE_LONG_PRESS, 80, 5)));
    TEST_ASSERT_EQUAL_INT16(-5, delta(SLATE_COUNT_LEFT_RIGHT, ev(SLATE_GESTURE_LONG_PRESS, 20, 5)));
}

static void test_no_event_and_bad_mode_give_zero(void)
{
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_BOTTOM_TOP, ev(SLATE_GESTURE_NONE, 5, 5)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_MODE_COUNT, ev(SLATE_GESTURE_TAP, 5, 5)));
}

// The whole chain on a 100 x 60 panel: samples in, damage out (clamped 0..99 by slate_game).
typedef struct { bool pressed; int x, y; uint32_t t; bool poll; } sample_t;

static int damage_after(slate_count_mode_t mode, int start, const sample_t *steps, int n)
{
    slate_gesture_config_t cfg;
    slate_gesture_t g;
    slate_gesture_config_defaults(&cfg);
    slate_gesture_init(&g, &cfg);
    slate_game_t game;
    slate_game_new(&game, 1);
    game.damage[0] = (uint8_t)start;
    for (int i = 0; i < n; i++) {
        const slate_gesture_event_t e = steps[i].poll
            ? slate_gesture_poll(&g, steps[i].t)
            : slate_gesture_feed(&g, steps[i].pressed, (int16_t)steps[i].x, (int16_t)steps[i].y, steps[i].t);
        slate_game_adjust(&game, 0, slate_counting_delta(mode, &e, LW, LH));
    }
    return game.damage[0];
}

static void test_a_moved_short_press_counts_one_at_the_start_half(void)
{
    const sample_t s[] = {
        { true, 80, 30, 0, false }, { true, 20, 50, 60, false }, { false, 0, 0, 120, false },
    };
    TEST_ASSERT_EQUAL_INT(11, damage_after(SLATE_COUNT_LEFT_RIGHT, 10, s, 3));   // started right: +1
    const sample_t u[] = {
        { true, 20, 30, 0, false }, { true, 90, 30, 60, false }, { false, 0, 0, 120, false },
    };
    TEST_ASSERT_EQUAL_INT(9, damage_after(SLATE_COUNT_LEFT_RIGHT, 10, u, 3));    // started left: -1
}

static void test_a_hold_counts_five_once_even_when_it_drifts(void)
{
    const sample_t s[] = {
        { true, 80, 30, 0, false }, { true, 10, 30, 100, false }, { true, 10, 30, 460, false },
        { true, 10, 30, 800, false }, { false, 0, 0, 900, true }, { false, 0, 0, 1000, false },
    };
    // +5 at 460 ms (start half is the right one), nothing after.
    TEST_ASSERT_EQUAL_INT(15, damage_after(SLATE_COUNT_LEFT_RIGHT, 10, s, 6));
}

static void test_damage_clamps_at_zero_and_ninety_nine(void)
{
    const sample_t minus[] = {
        { true, 5, 30, 0, false }, { true, 5, 30, 460, false }, { false, 0, 0, 500, false },
    };
    TEST_ASSERT_EQUAL_INT(0, damage_after(SLATE_COUNT_LEFT_RIGHT, 3, minus, 3));
    const sample_t plus[] = {
        { true, 95, 30, 0, false }, { true, 95, 30, 460, false }, { false, 0, 0, 500, false },
    };
    TEST_ASSERT_EQUAL_INT(99, damage_after(SLATE_COUNT_LEFT_RIGHT, 97, plus, 3));
    const sample_t top[] = {
        { true, 50, 5, 0, false }, { false, 0, 0, 50, false },
    };
    TEST_ASSERT_EQUAL_INT(99, damage_after(SLATE_COUNT_BOTTOM_TOP, 99, top, 2));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_bottom_top_taps_by_half);
    RUN_TEST(test_left_right_taps_by_half);
    RUN_TEST(test_a_hold_is_plus_or_minus_five_by_half);
    RUN_TEST(test_no_event_and_bad_mode_give_zero);
    RUN_TEST(test_a_moved_short_press_counts_one_at_the_start_half);
    RUN_TEST(test_a_hold_counts_five_once_even_when_it_drifts);
    RUN_TEST(test_damage_clamps_at_zero_and_ninety_nine);
    return UNITY_END();
}
