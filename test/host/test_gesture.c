#include "slate_gesture.h"
#include "unity.h"

static slate_gesture_t g;

void setUp(void)
{
    slate_gesture_config_t cfg;
    slate_gesture_config_defaults(&cfg);
    slate_gesture_init(&g, &cfg);
}
void tearDown(void) {}

static void expect_type(slate_gesture_type_t t, slate_gesture_event_t ev)
{
    TEST_ASSERT_EQUAL(t, ev.type);
}

static void test_defaults(void)
{
    slate_gesture_config_t c;
    slate_gesture_config_defaults(&c);
    TEST_ASSERT_EQUAL_UINT16(10, c.slop_px);
    TEST_ASSERT_EQUAL_UINT32(450, c.long_press_ms);
    TEST_ASSERT_EQUAL_UINT32(150, c.repeat_ms);
    TEST_ASSERT_EQUAL_UINT16(24, c.step_px);
}

static void test_zero_step_px_is_made_safe(void)
{
    slate_gesture_config_t c;
    slate_gesture_config_defaults(&c);
    c.step_px = 0;
    slate_gesture_init(&g, &c);
    slate_gesture_feed(&g, true, 0, 0, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 0, 15, 10);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_DRAG_STEP, ev.type);
}

static void test_idle_does_nothing(void)
{
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 0, 0, 0));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 100000));
}

static void test_quick_press_release_is_a_tap_at_the_press_point(void)
{
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 100, 200, 1000));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 103, 202, 1050));
    slate_gesture_event_t ev = slate_gesture_feed(&g, false, 0, 0, 1100);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_TAP, ev.type);
    TEST_ASSERT_EQUAL_INT16(100, ev.x);
    TEST_ASSERT_EQUAL_INT16(200, ev.y);
    // The gesture is over.
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 0, 0, 1200));
}

static void test_movement_within_slop_is_still_a_tap(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    slate_gesture_feed(&g, true, 106, 108, 40);    // 10 px away, exactly the slop
    expect_type(SLATE_GESTURE_TAP, slate_gesture_feed(&g, false, 0, 0, 80));
}

static void test_tap_just_under_the_long_press_time(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    expect_type(SLATE_GESTURE_TAP, slate_gesture_feed(&g, false, 5, 5, 449));
}

static void test_release_at_the_long_press_time_without_poll_gives_nothing(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 5, 5, 450));
}

static void test_long_press_fires_once_then_repeats(void)
{
    slate_gesture_feed(&g, true, 50, 60, 0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 449));
    slate_gesture_event_t ev = slate_gesture_poll(&g, 450);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_LONG_PRESS, ev.type);
    TEST_ASSERT_EQUAL_INT16(50, ev.x);
    TEST_ASSERT_EQUAL_INT16(60, ev.y);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 451));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 50, 60, 499));   // keeps the hold alive
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 599));
    expect_type(SLATE_GESTURE_REPEAT, slate_gesture_poll(&g, 600));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 700));
    expect_type(SLATE_GESTURE_REPEAT, slate_gesture_poll(&g, 750));
}

static void test_long_press_can_fire_from_feed(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    expect_type(SLATE_GESTURE_LONG_PRESS, slate_gesture_feed(&g, true, 5, 5, 460));
    expect_type(SLATE_GESTURE_REPEAT, slate_gesture_feed(&g, true, 5, 5, 620));
}

static void test_release_after_long_press_gives_no_event(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    slate_gesture_poll(&g, 450);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 5, 5, 500));
    // A new press works normally afterwards.
    slate_gesture_feed(&g, true, 7, 7, 1000);
    expect_type(SLATE_GESTURE_TAP, slate_gesture_feed(&g, false, 7, 7, 1050));
}

static void test_movement_while_held_is_ignored(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    slate_gesture_poll(&g, 450);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 100, 300, 500));
    expect_type(SLATE_GESTURE_REPEAT, slate_gesture_feed(&g, true, 100, 300, 600));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 0, 0, 650));
}

static void test_moving_past_slop_cancels_the_long_press(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 100, 112, 100));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 100, 112, 590));   // no long press
    TEST_ASSERT_FALSE(g.held);
}

static void test_drag_steps_every_step_px(void)
{
    slate_gesture_feed(&g, true, 100, 300, 0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 100, 290, 10));   // inside slop
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 101, 277, 20));   // 23 px
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 101, 276, 30);         // 24 px
    TEST_ASSERT_EQUAL(SLATE_GESTURE_DRAG_STEP, ev.type);
    TEST_ASSERT_EQUAL(SLATE_DIR_UP, ev.dir);
    TEST_ASSERT_EQUAL_UINT8(1, ev.steps);
    TEST_ASSERT_EQUAL_INT16(276, ev.y);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 101, 260, 40));
    ev = slate_gesture_feed(&g, true, 101, 250, 50);   // 50 px total: second step
    TEST_ASSERT_EQUAL(SLATE_GESTURE_DRAG_STEP, ev.type);
    TEST_ASSERT_EQUAL_UINT8(1, ev.steps);
}

static void test_a_fast_move_reports_several_steps_at_once(void)
{
    slate_gesture_feed(&g, true, 50, 50, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 50, 50 + 24 * 3 + 5, 10);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_DRAG_STEP, ev.type);
    TEST_ASSERT_EQUAL(SLATE_DIR_DOWN, ev.dir);
    TEST_ASSERT_EQUAL_UINT8(3, ev.steps);
    // The 5 px remainder carries over.
    ev = slate_gesture_feed(&g, true, 50, 50 + 24 * 4, 20);
    TEST_ASSERT_EQUAL_UINT8(1, ev.steps);
}

static void test_steps_are_capped_at_255(void)
{
    slate_gesture_config_t c;
    slate_gesture_config_defaults(&c);
    c.step_px = 1;
    slate_gesture_init(&g, &c);
    slate_gesture_feed(&g, true, 0, 0, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 1000, 0, 10);
    TEST_ASSERT_EQUAL_UINT8(255, ev.steps);
    TEST_ASSERT_EQUAL(SLATE_DIR_RIGHT, ev.dir);
    ev = slate_gesture_feed(&g, true, 1000, 0, 20);     // 745 left
    TEST_ASSERT_EQUAL_UINT8(255, ev.steps);
    slate_gesture_feed(&g, true, 1000, 0, 30);
    ev = slate_gesture_feed(&g, true, 1000, 0, 40);
    TEST_ASSERT_EQUAL_UINT8(235, ev.steps);
}

static void test_horizontal_drag_and_reversal(void)
{
    slate_gesture_feed(&g, true, 200, 200, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 170, 205, 10);
    TEST_ASSERT_EQUAL(SLATE_DIR_LEFT, ev.dir);
    // Axis is locked: a big vertical move doesn't change direction.
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 172, 400, 20));
    // Moving back right across the anchor steps the other way.
    ev = slate_gesture_feed(&g, true, 200, 400, 30);
    TEST_ASSERT_EQUAL(SLATE_DIR_RIGHT, ev.dir);
    TEST_ASSERT_EQUAL_UINT8(1, ev.steps);
}

static void test_dominant_axis_is_picked_when_slop_is_crossed(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 140, 120, 10);   // mostly horizontal
    TEST_ASSERT_EQUAL(SLATE_DIR_RIGHT, ev.dir);
    // Equal movement counts as vertical.
    slate_gesture_reset(&g);
    slate_gesture_feed(&g, true, 100, 100, 100);
    ev = slate_gesture_feed(&g, true, 130, 130, 110);
    TEST_ASSERT_EQUAL(SLATE_DIR_DOWN, ev.dir);
}

static void test_swipe_on_release_reports_direction_and_distance(void)
{
    slate_gesture_feed(&g, true, 100, 300, 0);
    slate_gesture_feed(&g, true, 100, 250, 50);
    slate_gesture_event_t ev = slate_gesture_feed(&g, false, 0, 0, 100);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_SWIPE, ev.type);
    TEST_ASSERT_EQUAL(SLATE_DIR_UP, ev.dir);
    TEST_ASSERT_EQUAL_INT16(50, ev.distance);
    TEST_ASSERT_EQUAL_INT16(250, ev.y);   // last pressed point, not the release sample
}

static void test_swipe_all_directions(void)
{
    const struct { int dx, dy; slate_dir_t dir; } cases[] = {
        { 0, 40, SLATE_DIR_DOWN }, { 0, -40, SLATE_DIR_UP },
        { 40, 0, SLATE_DIR_RIGHT }, { -40, 0, SLATE_DIR_LEFT },
    };
    for (unsigned i = 0; i < 4; i++) {
        slate_gesture_reset(&g);
        slate_gesture_feed(&g, true, 100, 100, 0);
        slate_gesture_feed(&g, true, (int16_t)(100 + cases[i].dx), (int16_t)(100 + cases[i].dy), 20);
        slate_gesture_event_t ev = slate_gesture_feed(&g, false, 0, 0, 40);
        TEST_ASSERT_EQUAL(SLATE_GESTURE_SWIPE, ev.type);
        TEST_ASSERT_EQUAL(cases[i].dir, ev.dir);
        TEST_ASSERT_EQUAL_INT16(40, ev.distance);
    }
}

static void test_slow_swipe_is_still_a_swipe(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    for (uint32_t t = 100; t <= 2000; t += 100) {
        slate_gesture_feed(&g, true, 100, 130, t);
    }
    expect_type(SLATE_GESTURE_SWIPE, slate_gesture_feed(&g, false, 0, 0, 2100));
}

static void test_lost_release_is_recovered_by_poll_as_a_tap(void)
{
    slate_gesture_feed(&g, true, 10, 20, 0);
    slate_gesture_feed(&g, true, 10, 20, 100);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 400));
    slate_gesture_event_t ev = slate_gesture_poll(&g, 601);   // 501 ms since last sample
    TEST_ASSERT_EQUAL(SLATE_GESTURE_TAP, ev.type);
    TEST_ASSERT_EQUAL_INT16(10, ev.x);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 700));
}

static void test_lost_release_after_a_drag_gives_a_swipe(void)
{
    slate_gesture_feed(&g, true, 10, 200, 0);
    slate_gesture_feed(&g, true, 10, 140, 50);
    expect_type(SLATE_GESTURE_SWIPE, slate_gesture_poll(&g, 1000));
}

static void test_lost_release_while_held_gives_nothing(void)
{
    slate_gesture_feed(&g, true, 10, 20, 0);
    slate_gesture_poll(&g, 450);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 2000));
    TEST_ASSERT_FALSE(g.down);
}

static void test_new_press_after_a_lost_release_finishes_the_old_gesture(void)
{
    slate_gesture_feed(&g, true, 10, 20, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 200, 300, 2000);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_TAP, ev.type);
    TEST_ASSERT_EQUAL_INT16(10, ev.x);
    // And the new press is under way.
    ev = slate_gesture_feed(&g, false, 0, 0, 2050);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_TAP, ev.type);
    TEST_ASSERT_EQUAL_INT16(200, ev.x);
}

static void test_release_sample_after_a_lost_release_reports_the_old_gesture(void)
{
    slate_gesture_feed(&g, true, 10, 20, 0);
    expect_type(SLATE_GESTURE_TAP, slate_gesture_feed(&g, false, 0, 0, 3000));
}

static void test_timeout_can_be_disabled(void)
{
    slate_gesture_config_t c;
    slate_gesture_config_defaults(&c);
    c.release_timeout_ms = 0;
    slate_gesture_init(&g, &c);
    slate_gesture_feed(&g, true, 10, 20, 0);
    expect_type(SLATE_GESTURE_LONG_PRESS, slate_gesture_poll(&g, 100000));
}

static void test_time_wraparound(void)
{
    const uint32_t t0 = 0xFFFFFF00u;
    slate_gesture_feed(&g, true, 10, 20, t0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, t0 + 400));
    expect_type(SLATE_GESTURE_LONG_PRESS, slate_gesture_poll(&g, t0 + 450));
    slate_gesture_reset(&g);
    slate_gesture_feed(&g, true, 10, 20, t0);
    expect_type(SLATE_GESTURE_TAP, slate_gesture_feed(&g, false, 10, 20, t0 + 300));
}

static void test_reset_forgets_the_gesture_but_keeps_config(void)
{
    slate_gesture_config_t c;
    slate_gesture_config_defaults(&c);
    c.long_press_ms = 111;
    slate_gesture_init(&g, &c);
    slate_gesture_feed(&g, true, 10, 20, 0);
    slate_gesture_reset(&g);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 5000));
    TEST_ASSERT_EQUAL_UINT32(111, g.cfg.long_press_ms);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_defaults);
    RUN_TEST(test_zero_step_px_is_made_safe);
    RUN_TEST(test_idle_does_nothing);
    RUN_TEST(test_quick_press_release_is_a_tap_at_the_press_point);
    RUN_TEST(test_movement_within_slop_is_still_a_tap);
    RUN_TEST(test_tap_just_under_the_long_press_time);
    RUN_TEST(test_release_at_the_long_press_time_without_poll_gives_nothing);
    RUN_TEST(test_long_press_fires_once_then_repeats);
    RUN_TEST(test_long_press_can_fire_from_feed);
    RUN_TEST(test_release_after_long_press_gives_no_event);
    RUN_TEST(test_movement_while_held_is_ignored);
    RUN_TEST(test_moving_past_slop_cancels_the_long_press);
    RUN_TEST(test_drag_steps_every_step_px);
    RUN_TEST(test_a_fast_move_reports_several_steps_at_once);
    RUN_TEST(test_steps_are_capped_at_255);
    RUN_TEST(test_horizontal_drag_and_reversal);
    RUN_TEST(test_dominant_axis_is_picked_when_slop_is_crossed);
    RUN_TEST(test_swipe_on_release_reports_direction_and_distance);
    RUN_TEST(test_swipe_all_directions);
    RUN_TEST(test_slow_swipe_is_still_a_swipe);
    RUN_TEST(test_lost_release_is_recovered_by_poll_as_a_tap);
    RUN_TEST(test_lost_release_after_a_drag_gives_a_swipe);
    RUN_TEST(test_lost_release_while_held_gives_nothing);
    RUN_TEST(test_new_press_after_a_lost_release_finishes_the_old_gesture);
    RUN_TEST(test_release_sample_after_a_lost_release_reports_the_old_gesture);
    RUN_TEST(test_timeout_can_be_disabled);
    RUN_TEST(test_time_wraparound);
    RUN_TEST(test_reset_forgets_the_gesture_but_keeps_config);
    return UNITY_END();
}
