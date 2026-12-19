#include <string.h>

#include "slate_touch.h"
#include "unity.h"

static slate_touch_t t;

void setUp(void) { slate_touch_init(&t, 320, 480); }
void tearDown(void) {}

// Feed a read given as up to 14 bytes (zero padded).
static slate_touch_state_t feed_n(const uint8_t *bytes, size_t n)
{
    uint8_t buf[14] = { 0 };
    memcpy(buf, bytes, n);
    return slate_touch_feed(&t, buf, sizeof(buf), true);
}
#define FEED(...) feed_n((const uint8_t[]){ __VA_ARGS__ }, sizeof((const uint8_t[]){ __VA_ARGS__ }))

// A normal contact read at (x, y), both below 4096.
static slate_touch_state_t contact(int x, int y)
{
    return FEED(0x00, 0x01, (uint8_t)(0x80 | (x >> 8)), (uint8_t)x, (uint8_t)(y >> 8), (uint8_t)y);
}

static slate_touch_state_t lift(void)
{
    return FEED(0x00, 0x01, 0x40, 0x9f, 0x00, 0xf1);
}

static slate_touch_state_t garbled(void)
{
    return FEED(0xff, 0xff, 0xff, 0x0b, 0x0c, 0x0c);
}

static void check(slate_touch_state_t s, bool pressed, int x, int y)
{
    TEST_ASSERT_EQUAL(pressed, s.pressed);
    TEST_ASSERT_EQUAL_INT16(x, s.x);
    TEST_ASSERT_EQUAL_INT16(y, s.y);
}

static void test_init_released(void)
{
    TEST_ASSERT_FALSE(t.held);
    TEST_ASSERT_EQUAL_INT16(320, t.width);
}

static void test_normal_contact_and_lift(void)
{
    check(contact(156, 237), true, 156, 237);
    check(contact(160, 240), true, 160, 240);
    // The lift releases at once and keeps the last point.
    check(lift(), false, 160, 240);
    // A down event (0) also presses.
    check(FEED(0x00, 0x01, 0x00, 0x20, 0x00, 0x30), true, 0x20, 0x30);
}

static void test_failed_read_and_short_buffer(void)
{
    uint8_t buf[14] = { 0, 1, 0x80, 10, 0, 10 };
    check(slate_touch_feed(&t, buf, sizeof(buf), false), false, 0, 0);
    check(slate_touch_feed(&t, buf, 5, true), false, 0, 0);
    check(slate_touch_feed(&t, buf, 0, true), false, 0, 0);
}

static void test_garbled_never_starts_a_press(void)
{
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT_FALSE(garbled().pressed);
    }
    // Even a clean shifted frame does not start one.
    TEST_ASSERT_FALSE(FEED(0x80, 0x9c, 0x00, 0xed, 0x34, 0x35).pressed);
    TEST_ASSERT_FALSE(FEED(0x01, 0x80, 0xa6, 0x00, 0xe7, 0x40).pressed);
}

static void test_count_out_of_range_is_garbled(void)
{
    TEST_ASSERT_FALSE(FEED(0x00, 0x00, 0x80, 10, 0, 10).pressed);   // count 0
    TEST_ASSERT_FALSE(FEED(0x00, 0x03, 0x80, 10, 0, 10).pressed);   // count 3
    TEST_ASSERT_FALSE(contact(320, 10).pressed);                    // x out of range
    TEST_ASSERT_FALSE(contact(10, 480).pressed);                    // y out of range
    check(contact(319, 479), true, 319, 479);
    // While held, an out-of-range point is garbled too: the point stays.
    check(contact(400, 10), true, 319, 479);
}

static void test_garbled_keeps_press_until_limit(void)
{
    contact(100, 200);
    for (int i = 1; i < SLATE_TOUCH_RELEASE_READS; i++) {
        check(garbled(), true, 100, 200);
    }
    check(garbled(), false, 100, 200);
    check(garbled(), false, 100, 200);
}

static void test_good_read_resets_garbled_count(void)
{
    contact(100, 200);
    for (int round = 0; round < 3; round++) {
        for (int i = 1; i < SLATE_TOUCH_RELEASE_READS; i++) {
            TEST_ASSERT_TRUE(garbled().pressed);
        }
        check(contact(100, 200), true, 100, 200);
    }
}

static void test_point_after_garbled_not_used(void)
{
    contact(100, 200);
    garbled();
    check(contact(120, 215), true, 100, 200);   // jumped: ignored
    check(contact(101, 201), true, 101, 201);   // the next one counts
}

static void test_noise_samples_are_garbled(void)
{
    contact(100, 200);
    // 0c 0c 0c 0c 0c 0c: count 0x0c.
    check(FEED(0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c), true, 100, 200);
    // Shifted: event 0 is not a contact or lift.
    check(FEED(0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c), true, 100, 200);
    TEST_ASSERT_EQUAL_UINT8(2, t.garbled);
}

static void test_shifted_two_missing(void)
{
    contact(156, 237);
    slate_touch_state_t s = FEED(0x80, 0x9c, 0x00, 0xed, 0x34, 0x35);
    check(s, true, 156, 237);
    TEST_ASSERT_EQUAL_UINT8(0, t.garbled);
}

static void test_shifted_one_missing(void)
{
    contact(166, 231);
    check(FEED(0x01, 0x80, 0xa6, 0x00, 0xe7, 0x40), true, 166, 231);
    TEST_ASSERT_EQUAL_UINT8(0, t.garbled);
    // Count 2 is fine too.
    check(FEED(0x02, 0x80, 0xa6, 0x00, 0xe7, 0x40), true, 166, 231);
}

static void test_three_missing_stays_garbled(void)
{
    contact(166, 231);
    check(FEED(0xa6, 0x00, 0xe7, 0x44, 0x45, 0xff), true, 166, 231);
    TEST_ASSERT_EQUAL_UINT8(1, t.garbled);
}

static void test_shifted_resets_count_but_not_point(void)
{
    contact(156, 237);
    for (int i = 0; i < SLATE_TOUCH_RELEASE_READS - 1; i++) {
        garbled();
    }
    TEST_ASSERT_TRUE(t.held);
    // 10 px away: accepted, the point stays.
    check(FEED(0x80, 0xa6, 0x00, 0xed), true, 156, 237);
    TEST_ASSERT_EQUAL_UINT8(0, t.garbled);
    // The read after a shifted one counts as "after garbled": its point is not used.
    check(contact(160, 240), true, 156, 237);
    check(contact(160, 240), true, 160, 240);
}

static void test_shifted_distance_limit(void)
{
    contact(156, 237);
    // 20 px on x: accepted (0x9c + 20 = 0xb0).
    garbled();
    FEED(0x80, 0xb0, 0x00, 0xed);
    TEST_ASSERT_EQUAL_UINT8(0, t.garbled);
    // 21 px on x: garbled.
    FEED(0x80, 0xb1, 0x00, 0xed);
    TEST_ASSERT_EQUAL_UINT8(1, t.garbled);
    // 21 px on y.
    FEED(0x80, 0x9c, 0x01, 0x02);   // y = 258
    TEST_ASSERT_EQUAL_UINT8(2, t.garbled);
    // 20 px on y (257 = 0x101 is 20 away).
    FEED(0x80, 0x9c, 0x01, 0x01);
    TEST_ASSERT_EQUAL_UINT8(0, t.garbled);
}

static void test_shifted_out_of_range_rejected(void)
{
    contact(310, 470);
    garbled();
    // x = 0x142 = 322: within 20 px of 310 but out of range.
    FEED(0x81, 0x42, 0x01, 0xd6);
    TEST_ASSERT_EQUAL_UINT8(2, t.garbled);
}

static void test_shifted_lift_releases_at_once(void)
{
    contact(159, 241);
    check(FEED(0x40, 0x9f, 0x00, 0xf1), false, 159, 241);   // two missing
    contact(159, 241);
    check(FEED(0x01, 0x40, 0x9f, 0x00, 0xf1), false, 159, 241);   // one missing
    // A far-away shifted lift is not trusted.
    contact(159, 241);
    check(FEED(0x40, 0x10, 0x00, 0xf1), true, 159, 241);
}

static void test_shifted_not_tried_when_not_held(void)
{
    FEED(0x80, 0x9c, 0x00, 0xed, 0x34, 0x35);
    FEED(0x40, 0x9f, 0x00, 0xf1);
    TEST_ASSERT_FALSE(t.held);
    TEST_ASSERT_EQUAL_UINT8(0, t.garbled);
}

static void test_shifted_not_tried_after_failed_read(void)
{
    contact(156, 237);
    uint8_t buf[14] = { 0x80, 0x9c, 0x00, 0xed };
    slate_touch_feed(&t, buf, sizeof(buf), false);
    TEST_ASSERT_EQUAL_UINT8(1, t.garbled);
}

static void test_short_buffers_skip_shifted(void)
{
    contact(156, 237);
    uint8_t buf[14] = { 0x01, 0x80, 0x9c, 0x00, 0xed };
    slate_touch_feed(&t, buf, 4, true);   // too short for one missing, and not a two-missing frame
    TEST_ASSERT_EQUAL_UINT8(1, t.garbled);
    slate_touch_feed(&t, buf, 3, true);
    TEST_ASSERT_EQUAL_UINT8(2, t.garbled);
}

static void test_release_then_new_press(void)
{
    contact(100, 100);
    lift();
    garbled();
    TEST_ASSERT_FALSE(t.held);
    // The after-garbled flag does not leak into a new press.
    check(contact(200, 300), true, 200, 300);
}

static void test_long_hold_replay_is_one_press(void)
{
    // About 10 s at 16 ms with the measured mix: ~30 % garbled, in runs.
    int presses = 0, releases = 0;
    bool was = false;
    uint32_t seed = 12345;
    check(contact(156, 237), true, 156, 237);
    was = true;
    presses = 1;
    int garbled_run = 0;
    for (int i = 0; i < 625; i++) {
        seed = seed * 1103515245u + 12345u;
        const uint32_t r = (seed >> 16) % 100;
        slate_touch_state_t s;
        if (r < 40) {
            s = contact(156 + (int)(r % 3), 237);
            garbled_run = 0;
        } else if (r < 55) {
            s = FEED(0x80, 0x9c, 0x00, 0xed, 0x34, 0x35);   // shifted, 2 missing
            garbled_run = 0;
        } else if (r < 65) {
            s = FEED(0x01, 0x80, 0x9c, 0x00, 0xed, 0x40);   // shifted, 1 missing
            garbled_run = 0;
        } else if (r < 85) {
            s = FEED(0x9c, 0x00, 0xed, 0x44, 0x45, 0xff);   // 3 missing
            garbled_run++;
        } else {
            s = garbled();
            garbled_run++;
        }
        if (garbled_run >= SLATE_TOUCH_RELEASE_READS) {
            garbled_run = 0;
            contact(156, 237);   // keep the replay valid: no run reaches the limit
        }
        if (s.pressed && !was) {
            presses++;
        }
        if (!s.pressed && was) {
            releases++;
        }
        was = s.pressed;
    }
    TEST_ASSERT_EQUAL_INT(1, presses);
    TEST_ASSERT_EQUAL_INT(0, releases);
    check(lift(), false, t.x, t.y);
}

static void test_quick_taps_stay_separate(void)
{
    int presses = 0;
    bool was = false;
    for (int tap = 0; tap < 15; tap++) {
        slate_touch_state_t s;
        for (int i = 0; i < 3; i++) {
            s = (i == 1) ? garbled() : contact(100 + tap, 200);
            if (s.pressed && !was) {
                presses++;
            }
            was = s.pressed;
        }
        s = lift();
        TEST_ASSERT_FALSE(s.pressed);
        was = false;
        // A tap right after a lift is not blocked by anything.
    }
    TEST_ASSERT_EQUAL_INT(15, presses);
}

static void test_poll_starts_fast_and_slows_after_linger(void)
{
    slate_touch_poll_t p;
    slate_touch_poll_init(&p, 1000);
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_FAST_MS, slate_touch_poll_next(&p, false, 1016));
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_FAST_MS, slate_touch_poll_next(&p, false, 1000 + SLATE_TOUCH_POLL_LINGER_MS - 1));
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_SLOW_MS, slate_touch_poll_next(&p, false, 1000 + SLATE_TOUCH_POLL_LINGER_MS));
}

static void test_poll_pressed_read_is_fast_at_once_and_restarts_linger(void)
{
    slate_touch_poll_t p;
    slate_touch_poll_init(&p, 0);
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_SLOW_MS, slate_touch_poll_next(&p, false, 20000));
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_FAST_MS, slate_touch_poll_next(&p, true, 20033));   // same read
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_FAST_MS, slate_touch_poll_next(&p, false, 20033 + 4999));
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_SLOW_MS, slate_touch_poll_next(&p, false, 20033 + 5000));
}

static void test_poll_held_finger_stays_fast_and_wraparound(void)
{
    slate_touch_poll_t p;
    slate_touch_poll_init(&p, 0xFFFFFF00u);
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_FAST_MS, slate_touch_poll_next(&p, true, 0xFFFFFF10u));
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_FAST_MS, slate_touch_poll_next(&p, false, 0x00000100u));   // wrapped, 496 ms after the press
    TEST_ASSERT_EQUAL_UINT32(SLATE_TOUCH_POLL_SLOW_MS, slate_touch_poll_next(&p, false, 0xFFFFFF10u + 6000u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_released);
    RUN_TEST(test_normal_contact_and_lift);
    RUN_TEST(test_failed_read_and_short_buffer);
    RUN_TEST(test_garbled_never_starts_a_press);
    RUN_TEST(test_count_out_of_range_is_garbled);
    RUN_TEST(test_garbled_keeps_press_until_limit);
    RUN_TEST(test_good_read_resets_garbled_count);
    RUN_TEST(test_point_after_garbled_not_used);
    RUN_TEST(test_noise_samples_are_garbled);
    RUN_TEST(test_shifted_two_missing);
    RUN_TEST(test_shifted_one_missing);
    RUN_TEST(test_three_missing_stays_garbled);
    RUN_TEST(test_shifted_resets_count_but_not_point);
    RUN_TEST(test_shifted_distance_limit);
    RUN_TEST(test_shifted_out_of_range_rejected);
    RUN_TEST(test_shifted_lift_releases_at_once);
    RUN_TEST(test_shifted_not_tried_when_not_held);
    RUN_TEST(test_shifted_not_tried_after_failed_read);
    RUN_TEST(test_short_buffers_skip_shifted);
    RUN_TEST(test_release_then_new_press);
    RUN_TEST(test_long_hold_replay_is_one_press);
    RUN_TEST(test_quick_taps_stay_separate);
    RUN_TEST(test_poll_starts_fast_and_slows_after_linger);
    RUN_TEST(test_poll_pressed_read_is_fast_at_once_and_restarts_linger);
    RUN_TEST(test_poll_held_finger_stays_fast_and_wraparound);
    return UNITY_END();
}
