#include "slate_counting.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

#define LW 100
#define LH 60

static slate_gesture_event_t ev(slate_gesture_type_t t, int x, int y, slate_dir_t d, uint8_t steps)
{
    slate_gesture_event_t e = { .type = t, .dir = d, .x = (int16_t)x, .y = (int16_t)y, .steps = steps };
    return e;
}

static int16_t delta(slate_count_mode_t m, uint8_t rep, slate_gesture_event_t e)
{
    return slate_counting_delta(m, rep, &e, LW, LH);
}

static void test_bottom_top_taps_by_half(void)
{
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_TAP, 90, 0, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_TAP, 5, 29, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_TAP, 5, 30, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_TAP, 5, 59, SLATE_DIR_NONE, 0)));
}

static void test_left_right_taps_by_half(void)
{
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_TAP, 0, 5, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_TAP, 49, 5, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_TAP, 50, 5, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_TAP, 99, 59, SLATE_DIR_NONE, 0)));
}

static void test_long_press_and_repeat_use_repeat_step(void)
{
    const slate_gesture_type_t types[2] = { SLATE_GESTURE_LONG_PRESS, SLATE_GESTURE_REPEAT };
    for (int i = 0; i < 2; i++) {
        TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(types[i], 5, 5, SLATE_DIR_NONE, 0)));
        TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(types[i], 5, 50, SLATE_DIR_NONE, 0)));
        TEST_ASSERT_EQUAL_INT16(5, delta(SLATE_COUNT_BOTTOM_TOP, 5, ev(types[i], 5, 5, SLATE_DIR_NONE, 0)));
        TEST_ASSERT_EQUAL_INT16(-5, delta(SLATE_COUNT_BOTTOM_TOP, 5, ev(types[i], 5, 50, SLATE_DIR_NONE, 0)));
        TEST_ASSERT_EQUAL_INT16(5, delta(SLATE_COUNT_LEFT_RIGHT, 5, ev(types[i], 80, 5, SLATE_DIR_NONE, 0)));
        TEST_ASSERT_EQUAL_INT16(-1, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(types[i], 20, 5, SLATE_DIR_NONE, 0)));
        // Anything other than 5 means 1.
        TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, 3, ev(types[i], 5, 5, SLATE_DIR_NONE, 0)));
        TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, 0, ev(types[i], 5, 5, SLATE_DIR_NONE, 0)));
    }
}

static void test_drag_steps_bottom_top(void)
{
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_UP, 1)));
    TEST_ASSERT_EQUAL_INT16(3, delta(SLATE_COUNT_BOTTOM_TOP, 5, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_UP, 3)));
    TEST_ASSERT_EQUAL_INT16(-2, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_DOWN, 2)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_LEFT, 1)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_RIGHT, 1)));
}

static void test_drag_steps_left_right(void)
{
    TEST_ASSERT_EQUAL_INT16(1, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_RIGHT, 1)));
    TEST_ASSERT_EQUAL_INT16(-4, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_LEFT, 4)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_UP, 1)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_LEFT_RIGHT, 1, ev(SLATE_GESTURE_DRAG_STEP, 0, 0, SLATE_DIR_DOWN, 1)));
}

static void test_other_events_and_bad_mode_give_zero(void)
{
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_SWIPE, 5, 5, SLATE_DIR_UP, 0)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_BOTTOM_TOP, 1, ev(SLATE_GESTURE_NONE, 5, 5, SLATE_DIR_NONE, 0)));
    TEST_ASSERT_EQUAL_INT16(0, delta(SLATE_COUNT_MODE_COUNT, 1, ev(SLATE_GESTURE_TAP, 5, 5, SLATE_DIR_NONE, 0)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_bottom_top_taps_by_half);
    RUN_TEST(test_left_right_taps_by_half);
    RUN_TEST(test_long_press_and_repeat_use_repeat_step);
    RUN_TEST(test_drag_steps_bottom_top);
    RUN_TEST(test_drag_steps_left_right);
    RUN_TEST(test_other_events_and_bad_mode_give_zero);
    return UNITY_END();
}
