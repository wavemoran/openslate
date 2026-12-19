#include "slate_power_key.h"
#include "unity.h"

static slate_power_key_t k;

// A fresh recognizer that has not seen a sample yet.
static void fresh(void)
{
    slate_power_key_config_t cfg;
    slate_power_key_config_defaults(&cfg);
    slate_power_key_init(&k, &cfg);
}

// Most tests start with the key up: the first sample is the one that is
// ignored when the key is already down.
void setUp(void)
{
    fresh();
    slate_power_key_feed(&k, false, 0);
}
void tearDown(void) {}

static slate_power_key_type_t feed(bool pressed, uint32_t t)
{
    return slate_power_key_feed(&k, pressed, t).type;
}

// Feed the level every 20 ms from `from` up to and including `to`; returns the
// first event that is not NONE or HOLD (or NONE if there was none).
static slate_power_key_type_t run(bool pressed, uint32_t from, uint32_t to)
{
    for (uint32_t t = from; t <= to; t += 20) {
        slate_power_key_type_t type = feed(pressed, t);
        if (type != SLATE_POWER_KEY_NONE && type != SLATE_POWER_KEY_HOLD) {
            return type;
        }
    }
    return SLATE_POWER_KEY_NONE;
}

static void test_defaults(void)
{
    slate_power_key_config_t c;
    slate_power_key_config_defaults(&c);
    TEST_ASSERT_EQUAL_UINT32(500, c.show_ms);
    TEST_ASSERT_EQUAL_UINT32(2000, c.off_ms);
}

static void test_init_keeps_off_above_show(void)
{
    slate_power_key_config_t c = { .show_ms = 300, .off_ms = 300 };
    slate_power_key_init(&k, &c);
    TEST_ASSERT_EQUAL_UINT32(301, k.cfg.off_ms);
}

static void test_idle_does_nothing(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(false, 0, 5000));
}

static void test_short_press_on_release(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 1000, 1200));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 1220));    // first released sample
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_SHORT_PRESS, feed(false, 1240));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(false, 1260, 3000));
}

static void test_short_press_released_just_before_show(void)
{
    // The press began at 1000 (first sample); released from 1480 (480 ms).
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 1000, 1460));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 1480));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_SHORT_PRESS, feed(false, 1500));
}

static void test_late_release_confirmation_is_judged_by_first_sample(void)
{
    // First released sample at 1480 is a short press even if the second one
    // only arrives after 1500 (a late sample).
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 1000, 1460));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 1480));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_SHORT_PRESS, feed(false, 1700));
}

static void test_press_time_is_the_first_sample_of_the_change(void)
{
    // The first pressed sample is at 1000, the second at 1300 (late).
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 1000));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 1300));
    slate_power_key_event_t ev = slate_power_key_feed(&k, true, 1500);
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD, ev.type);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, ev.progress);
}

static void test_hold_progress_from_show_to_off(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 480));
    slate_power_key_event_t ev = slate_power_key_feed(&k, true, 500);
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD, ev.type);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, ev.progress);
    ev = slate_power_key_feed(&k, true, 1250);
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD, ev.type);
    TEST_ASSERT_EQUAL_FLOAT(0.5f, ev.progress);
    ev = slate_power_key_feed(&k, true, 1980);
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD, ev.type);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.9867f, ev.progress);
}

static void test_cancel_when_released_between_show_and_off(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 1200));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 1220));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_CANCEL, feed(false, 1240));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(false, 1260, 4000));   // no back, no power off
}

static void test_release_exactly_at_show_is_a_cancel(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 480));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 500));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_CANCEL, feed(false, 520));
}

static void test_late_release_before_off_is_a_cancel_not_done(void)
{
    // First released sample at 1980, confirmed at 2100 (after off_ms).
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 1960));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 1980));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_CANCEL, feed(false, 2100));
}

static void test_unconfirmed_release_emits_nothing_past_off(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 1980));
    // One released sample at 2000: no HOLD and no HOLD_DONE while it is pending.
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 2000));
    // The glitch ends: the key is still down, and now it is done.
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD_DONE, feed(true, 2020));
}

static void test_hold_done_once_then_wait_for_release(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD_DONE, run(true, 0, 2200));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 2220, 5000));   // held on: nothing more
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 5020));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_RELEASED_AFTER_DONE, feed(false, 5040));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(false, 5060, 6000));  // once only
}

static void test_glitch_during_wait_for_release_is_ignored(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD_DONE, run(true, 0, 2200));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 2300));   // one sample only
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 2320));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 2340));
}

static void test_release_seen_late_after_full_hold(void)
{
    // Held until 2200 but only sampled twice: the first released sample says
    // it was held past off_ms, so HOLD_DONE, then the release is reported next.
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 0));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 20));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 2200));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD_DONE, feed(false, 2220));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_RELEASED_AFTER_DONE, feed(false, 2240));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 2260));
}

static void test_single_sample_press_glitch_is_ignored(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 0));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 20));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 40));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(false, 60, 3000));
}

static void test_single_sample_release_glitch_during_hold(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 700));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 720));   // glitch
    slate_power_key_event_t ev = slate_power_key_feed(&k, true, 740);
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD, ev.type);            // the hold carries on
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.16f, ev.progress);        // timed from the press at 0
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD_DONE, run(true, 780, 2100));
}

static void test_single_sample_release_glitch_during_short_press(void)
{
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 100));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 120));   // glitch
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 140));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 160));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_SHORT_PRESS, feed(false, 180));
}

static void test_key_down_at_start_is_ignored_until_released(void)
{
    fresh();
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 0, 5000));   // long: still nothing
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 5020));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 5040));    // released: no event
    // A new short press works afterwards.
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 6000, 6100));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 6120));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_SHORT_PRESS, feed(false, 6140));
}

static void test_start_glitch_while_ignored(void)
{
    fresh();
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 0));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, 20));   // one sample up: still ignored
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(true, 40));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, 60, 4000));
}

static void test_wraparound(void)
{
    const uint32_t start = 0xFFFFFF00u;
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, run(true, start, start + 100));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, start + 120));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_SHORT_PRESS, feed(false, start + 140));

    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_HOLD_DONE, run(true, start + 1000, start + 3500));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_NONE, feed(false, start + 3520));
    TEST_ASSERT_EQUAL(SLATE_POWER_KEY_RELEASED_AFTER_DONE, feed(false, start + 3540));
}

static void test_poll_idle_and_finger_rates(void)
{
    fresh();
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_FAST_MS, slate_power_key_poll_ms(&k, false, false));   // nothing sampled yet
    slate_power_key_feed(&k, false, 0);
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_IDLE_MS, slate_power_key_poll_ms(&k, false, false));
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_TOUCH_MS, slate_power_key_poll_ms(&k, false, true));
}

static void test_poll_goes_fast_on_first_differing_sample_and_during_a_press(void)
{
    feed(true, 50);   // the first sample of a press
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_FAST_MS, slate_power_key_poll_ms(&k, true, false));
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_FAST_MS, slate_power_key_poll_ms(&k, true, true));   // even with a finger
    feed(true, 70);   // confirmed: the press is in progress
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_FAST_MS, slate_power_key_poll_ms(&k, true, false));
    feed(false, 90);  // release, unconfirmed
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_FAST_MS, slate_power_key_poll_ms(&k, false, false));
    feed(false, 110); // confirmed: back to idle
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_IDLE_MS, slate_power_key_poll_ms(&k, false, false));
}

static void test_poll_glitch_returns_to_idle_rate(void)
{
    feed(true, 50);
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_FAST_MS, slate_power_key_poll_ms(&k, true, false));
    feed(false, 70);   // one sample only: not a press
    TEST_ASSERT_EQUAL_UINT32(SLATE_POWER_KEY_POLL_IDLE_MS, slate_power_key_poll_ms(&k, false, false));
}

// The slowest idle poll still confirms the shortest press (80 ms): the first
// sample is at most one idle period after the press began, and the second
// follows one fast period later.
static void test_short_press_of_80ms_is_seen_with_the_idle_poll(void)
{
    for (uint32_t offset = 0; offset < SLATE_POWER_KEY_POLL_IDLE_MS; offset++) {
        fresh();
        slate_power_key_feed(&k, false, 0);
        const uint32_t press_start = 1000 + offset, press_end = press_start + 80;
        uint32_t t = 1000;
        bool seen = false;
        while (t < 1400) {
            const bool level = t >= press_start && t < press_end;
            if (slate_power_key_feed(&k, level, t).type == SLATE_POWER_KEY_SHORT_PRESS) {
                seen = true;
            }
            t += slate_power_key_poll_ms(&k, level, false);
        }
        TEST_ASSERT_TRUE_MESSAGE(seen, "80 ms press missed");
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_defaults);
    RUN_TEST(test_init_keeps_off_above_show);
    RUN_TEST(test_idle_does_nothing);
    RUN_TEST(test_short_press_on_release);
    RUN_TEST(test_short_press_released_just_before_show);
    RUN_TEST(test_late_release_confirmation_is_judged_by_first_sample);
    RUN_TEST(test_press_time_is_the_first_sample_of_the_change);
    RUN_TEST(test_hold_progress_from_show_to_off);
    RUN_TEST(test_cancel_when_released_between_show_and_off);
    RUN_TEST(test_release_exactly_at_show_is_a_cancel);
    RUN_TEST(test_late_release_before_off_is_a_cancel_not_done);
    RUN_TEST(test_unconfirmed_release_emits_nothing_past_off);
    RUN_TEST(test_hold_done_once_then_wait_for_release);
    RUN_TEST(test_glitch_during_wait_for_release_is_ignored);
    RUN_TEST(test_release_seen_late_after_full_hold);
    RUN_TEST(test_single_sample_press_glitch_is_ignored);
    RUN_TEST(test_single_sample_release_glitch_during_hold);
    RUN_TEST(test_single_sample_release_glitch_during_short_press);
    RUN_TEST(test_key_down_at_start_is_ignored_until_released);
    RUN_TEST(test_start_glitch_while_ignored);
    RUN_TEST(test_wraparound);
    RUN_TEST(test_poll_idle_and_finger_rates);
    RUN_TEST(test_poll_goes_fast_on_first_differing_sample_and_during_a_press);
    RUN_TEST(test_poll_glitch_returns_to_idle_rate);
    RUN_TEST(test_short_press_of_80ms_is_seen_with_the_idle_poll);
    return UNITY_END();
}
