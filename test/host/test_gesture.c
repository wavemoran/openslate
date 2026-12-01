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
    TEST_ASSERT_EQUAL_UINT32(450, c.long_press_ms);
    TEST_ASSERT_EQUAL_UINT32(500, c.release_timeout_ms);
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

static void test_a_short_press_that_moves_is_a_tap_where_it_started(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    slate_gesture_feed(&g, true, 106, 108, 40);    // a little drift
    slate_gesture_feed(&g, true, 160, 300, 80);    // and then far past any slop
    slate_gesture_event_t ev = slate_gesture_feed(&g, false, 0, 0, 120);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_TAP, ev.type);
    TEST_ASSERT_EQUAL_INT16(100, ev.x);
    TEST_ASSERT_EQUAL_INT16(100, ev.y);
}

static void test_tap_just_under_the_long_press_time(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    expect_type(SLATE_GESTURE_TAP, slate_gesture_feed(&g, false, 5, 5, 449));
}

static void test_release_at_the_long_press_time_without_poll_fires_the_long_press(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    slate_gesture_event_t ev = slate_gesture_feed(&g, false, 5, 5, 450);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_LONG_PRESS, ev.type);
    TEST_ASSERT_EQUAL_INT16(5, ev.x);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 460));
}

static void test_long_press_fires_once_and_never_repeats(void)
{
    slate_gesture_feed(&g, true, 50, 60, 0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 449));
    slate_gesture_event_t ev = slate_gesture_poll(&g, 450);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_LONG_PRESS, ev.type);
    TEST_ASSERT_EQUAL_INT16(50, ev.x);
    TEST_ASSERT_EQUAL_INT16(60, ev.y);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, 451));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 50, 60, 499));   // keeps the hold alive
    for (uint32_t t = 500; t < 10000; t += 20) {
        expect_type(SLATE_GESTURE_NONE, slate_gesture_poll(&g, t));
        expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 50, 60, t));
    }
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 0, 0, 10000));   // release: nothing
}

static void test_long_press_can_fire_from_feed(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    expect_type(SLATE_GESTURE_LONG_PRESS, slate_gesture_feed(&g, true, 5, 5, 460));
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 5, 5, 620));
}

static void test_a_new_hold_after_release_gives_another_long_press(void)
{
    slate_gesture_feed(&g, true, 5, 5, 0);
    expect_type(SLATE_GESTURE_LONG_PRESS, slate_gesture_poll(&g, 450));
    slate_gesture_feed(&g, false, 5, 5, 500);
    slate_gesture_feed(&g, true, 5, 5, 600);
    expect_type(SLATE_GESTURE_LONG_PRESS, slate_gesture_poll(&g, 1050));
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

static void test_a_long_press_that_drifted_counts_at_the_start_point(void)
{
    slate_gesture_feed(&g, true, 100, 100, 0);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, true, 100, 160, 100));   // moves away
    slate_gesture_event_t ev = slate_gesture_feed(&g, true, 100, 300, 460);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_LONG_PRESS, ev.type);
    TEST_ASSERT_EQUAL_INT16(100, ev.x);
    TEST_ASSERT_EQUAL_INT16(100, ev.y);
    expect_type(SLATE_GESTURE_NONE, slate_gesture_feed(&g, false, 0, 0, 500));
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

static void test_lost_release_after_a_drag_is_still_a_tap(void)
{
    slate_gesture_feed(&g, true, 10, 200, 0);
    slate_gesture_feed(&g, true, 10, 140, 50);
    slate_gesture_event_t ev = slate_gesture_poll(&g, 1000);
    TEST_ASSERT_EQUAL(SLATE_GESTURE_TAP, ev.type);
    TEST_ASSERT_EQUAL_INT16(200, ev.y);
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
    RUN_TEST(test_idle_does_nothing);
    RUN_TEST(test_quick_press_release_is_a_tap_at_the_press_point);
    RUN_TEST(test_a_short_press_that_moves_is_a_tap_where_it_started);
    RUN_TEST(test_tap_just_under_the_long_press_time);
    RUN_TEST(test_release_at_the_long_press_time_without_poll_fires_the_long_press);
    RUN_TEST(test_long_press_fires_once_and_never_repeats);
    RUN_TEST(test_long_press_can_fire_from_feed);
    RUN_TEST(test_a_new_hold_after_release_gives_another_long_press);
    RUN_TEST(test_release_after_long_press_gives_no_event);
    RUN_TEST(test_a_long_press_that_drifted_counts_at_the_start_point);
    RUN_TEST(test_lost_release_is_recovered_by_poll_as_a_tap);
    RUN_TEST(test_lost_release_after_a_drag_is_still_a_tap);
    RUN_TEST(test_lost_release_while_held_gives_nothing);
    RUN_TEST(test_new_press_after_a_lost_release_finishes_the_old_gesture);
    RUN_TEST(test_release_sample_after_a_lost_release_reports_the_old_gesture);
    RUN_TEST(test_timeout_can_be_disabled);
    RUN_TEST(test_time_wraparound);
    RUN_TEST(test_reset_forgets_the_gesture_but_keeps_config);
    return UNITY_END();
}
