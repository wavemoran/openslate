#include <string.h>

#include "slate_touch.h"
#include "unity.h"

static slate_touch_t t;

void setUp(void) { slate_touch_init(&t, 320, 480); }
void tearDown(void) {}

// Feed a read given as up to 14 bytes (zero padded); returns both fingers.
static slate_touch_result_t feed_both(const uint8_t *bytes, size_t n)
{
    uint8_t buf[14] = { 0 };
    memcpy(buf, bytes, n);
    return slate_touch_feed(&t, buf, sizeof(buf), true);
}
#define BOTH(...) feed_both((const uint8_t[]){ __VA_ARGS__ }, sizeof((const uint8_t[]){ __VA_ARGS__ }))

// The same, for the single finger tests: the state of finger 0.
static slate_touch_state_t feed_n(const uint8_t *bytes, size_t n)
{
    return feed_both(bytes, n).finger[0];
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

static slate_touch_result_t garbled_both(void)
{
    return BOTH(0xff, 0xff, 0xff, 0x0b, 0x0c, 0x0c);
}

static void check(slate_touch_state_t s, bool pressed, int x, int y)
{
    TEST_ASSERT_EQUAL(pressed, s.pressed);
    TEST_ASSERT_EQUAL_INT16(x, s.x);
    TEST_ASSERT_EQUAL_INT16(y, s.y);
}

static void test_init_released(void)
{
    TEST_ASSERT_FALSE(t.finger[0].held);
    TEST_ASSERT_FALSE(t.finger[1].held);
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
    check(slate_touch_feed(&t, buf, sizeof(buf), false).finger[0], false, 0, 0);
    check(slate_touch_feed(&t, buf, 5, true).finger[0], false, 0, 0);
    check(slate_touch_feed(&t, buf, 0, true).finger[0], false, 0, 0);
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
    TEST_ASSERT_EQUAL_UINT8(2, t.finger[0].garbled);
}

static void test_shifted_two_missing(void)
{
    contact(156, 237);
    slate_touch_state_t s = FEED(0x80, 0x9c, 0x00, 0xed, 0x34, 0x35);
    check(s, true, 156, 237);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
}

static void test_shifted_one_missing(void)
{
    contact(166, 231);
    check(FEED(0x01, 0x80, 0xa6, 0x00, 0xe7, 0x40), true, 166, 231);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
    // Count 2 is fine too.
    check(FEED(0x02, 0x80, 0xa6, 0x00, 0xe7, 0x40), true, 166, 231);
}

static void test_three_missing_stays_garbled(void)
{
    contact(166, 231);
    check(FEED(0xa6, 0x00, 0xe7, 0x44, 0x45, 0xff), true, 166, 231);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[0].garbled);
}

static void test_shifted_resets_count_but_not_point(void)
{
    contact(156, 237);
    for (int i = 0; i < SLATE_TOUCH_RELEASE_READS - 1; i++) {
        garbled();
    }
    TEST_ASSERT_TRUE(t.finger[0].held);
    // 10 px away: accepted, the point stays.
    check(FEED(0x80, 0xa6, 0x00, 0xed), true, 156, 237);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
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
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
    // 21 px on x: garbled.
    FEED(0x80, 0xb1, 0x00, 0xed);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[0].garbled);
    // 21 px on y.
    FEED(0x80, 0x9c, 0x01, 0x02);   // y = 258
    TEST_ASSERT_EQUAL_UINT8(2, t.finger[0].garbled);
    // 20 px on y (257 = 0x101 is 20 away).
    FEED(0x80, 0x9c, 0x01, 0x01);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
}

static void test_shifted_out_of_range_rejected(void)
{
    contact(310, 470);
    garbled();
    // x = 0x142 = 322: within 20 px of 310 but out of range.
    FEED(0x81, 0x42, 0x01, 0xd6);
    TEST_ASSERT_EQUAL_UINT8(2, t.finger[0].garbled);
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
    TEST_ASSERT_FALSE(t.finger[0].held);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
}

static void test_shifted_not_tried_after_failed_read(void)
{
    contact(156, 237);
    uint8_t buf[14] = { 0x80, 0x9c, 0x00, 0xed };
    slate_touch_feed(&t, buf, sizeof(buf), false);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[0].garbled);
}

static void test_short_buffers_skip_shifted(void)
{
    contact(156, 237);
    uint8_t buf[14] = { 0x01, 0x80, 0x9c, 0x00, 0xed };
    slate_touch_feed(&t, buf, 4, true);   // too short for one missing, and not a two-missing frame
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[0].garbled);
    slate_touch_feed(&t, buf, 3, true);
    TEST_ASSERT_EQUAL_UINT8(2, t.finger[0].garbled);
}

static void test_release_then_new_press(void)
{
    contact(100, 100);
    lift();
    garbled();
    TEST_ASSERT_FALSE(t.finger[0].held);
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
    check(lift(), false, t.finger[0].x, t.finger[0].y);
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

// ---- Two fingers (real reads from the board, 2026-12-19) ----

static void check2(slate_touch_result_t r, bool p0, int x0, int y0, bool p1, int x1, int y1)
{
    check(r.finger[0], p0, x0, y0);
    check(r.finger[1], p1, x1, y1);
}

// id 0 contact at (259,445), id 1 down at (275,27).
#define TWO_HELD 0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x01, 0x13, 0x10, 0x1b, 0x17, 0x18

static void test_two_fingers_held_by_id(void)
{
    check2(BOTH(TWO_HELD), true, 259, 445, true, 275, 27);
    // The next read has id 1 as a contact.
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x81, 0x13, 0x10, 0x1b, 0x17, 0x18),
           true, 259, 445, true, 275, 27);
    TEST_ASSERT_TRUE(slate_touch_any_pressed(&(slate_touch_result_t){ .finger = { { false, 0, 0 }, { true, 0, 0 } } }));
    TEST_ASSERT_TRUE(slate_touch_any_pressed(&(slate_touch_result_t){ .finger = { { true, 0, 0 }, { false, 0, 0 } } }));
    TEST_ASSERT_FALSE(slate_touch_any_pressed(&(slate_touch_result_t){ .finger = { { false, 1, 1 }, { false, 2, 2 } } }));
}

static void test_one_finger_read_has_no_second(void)
{
    check2(BOTH(0x00, 0x01, 0x81, 0x03, 0x01, 0xbd, 0x15, 0x16, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff),
           true, 259, 445, false, 0, 0);
}

static void test_second_finger_taps_while_first_is_held(void)
{
    BOTH(TWO_HELD);
    // The second finger lifts (a lift in range), the first stays.
    check2(BOTH(0x00, 0x02, 0x81, 0x0a, 0x01, 0xbf, 0x3d, 0x3e, 0x41, 0x02, 0x10, 0x2a, 0x3e, 0x3f),
           true, 266, 447, false, 275, 27);
    check2(BOTH(0x00, 0x01, 0x81, 0x0a, 0x01, 0xbf, 0x3f, 0x40, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff),
           true, 266, 447, false, 275, 27);
}

static void test_first_lifts_second_comes_alone_in_first_slot(void)
{
    BOTH(TWO_HELD);
    check2(BOTH(0x00, 0x02, 0x40, 0xfa, 0x01, 0x35, 0x47, 0x48, 0x80, 0xf5, 0x10, 0x2a, 0x48, 0x49),
           false, 259, 445, true, 245, 42);
    // id 1 alone in the first slot: it is still finger 1, and finger 0 stays up.
    check2(BOTH(0x00, 0x01, 0x80, 0xfa, 0x11, 0x29, 0x32, 0x33, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff),
           false, 259, 445, true, 250, 297);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[1].missing);
    // Its lift, also alone in the first slot, releases it at once.
    check2(BOTH(0x00, 0x01, 0x40, 0xfe, 0x11, 0x2f, 0x67, 0x68, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff),
           false, 259, 445, false, 250, 297);
}

static void test_both_lift_together(void)
{
    BOTH(TWO_HELD);
    check2(BOTH(0x00, 0x02, 0x40, 0xfa, 0x01, 0x30, 0x57, 0x58, 0x40, 0xf4, 0x10, 0x26, 0x58, 0x59),
           false, 259, 445, false, 275, 27);
}

static void test_both_down_in_the_same_read(void)
{
    check2(BOTH(0x00, 0x02, 0x00, 0xfa, 0x01, 0x35, 0x39, 0x3a, 0x00, 0xf5, 0x10, 0x2a, 0x3a, 0x3b),
           true, 250, 309, true, 245, 42);
}

static void test_lone_finger_with_id_1(void)
{
    // Never started as id 0: finger 1 alone presses, moves and lifts.
    check2(BOTH(0x00, 0x01, 0x80, 0xfa, 0x11, 0x29, 0x32, 0x33), false, 0, 0, true, 250, 297);
    check2(BOTH(0x00, 0x01, 0x80, 0xfb, 0x11, 0x2a, 0x32, 0x33), false, 0, 0, true, 251, 298);
    // Shifted frames (2 and 1 bytes missing) are matched by id.
    check2(BOTH(0x80, 0xfb, 0x11, 0x2a, 0x32, 0x33), false, 0, 0, true, 251, 298);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[1].garbled);
    check2(BOTH(0x01, 0x80, 0xfb, 0x11, 0x2a, 0x32, 0x33), false, 0, 0, true, 251, 298);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[1].garbled);
    // A shifted frame with another id does not count for it.
    BOTH(0x80, 0xfb, 0x01, 0x2a, 0x32, 0x33);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[1].garbled);
    check2(BOTH(0x40, 0xfb, 0x11, 0x2a, 0x32, 0x33), false, 0, 0, false, 251, 298);
}

static void test_shifted_frame_with_two_fingers(void)
{
    // 81 06 01 b7 3b 3c 81 0f 10 21 3c 3d f2 0c: two missing, two fingers.
    BOTH(0x00, 0x02, 0x81, 0x06, 0x01, 0xb7, 0x00, 0x00, 0x81, 0x0f, 0x10, 0x21, 0x00, 0x00);
    garbled();
    check2(BOTH(0x81, 0x06, 0x01, 0xb7, 0x3b, 0x3c, 0x81, 0x0f, 0x10, 0x21, 0x3c, 0x3d, 0xf2, 0x0c),
           true, 262, 439, true, 271, 33);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[1].garbled);
    // Both lifts in a shifted frame.
    check2(BOTH(0x41, 0x06, 0x01, 0xb7, 0x3b, 0x3c, 0x41, 0x0f, 0x10, 0x21, 0x3c, 0x3d),
           false, 262, 439, false, 271, 33);
}

static void test_shifted_frame_one_missing_two_fingers(void)
{
    BOTH(0x00, 0x02, 0x81, 0x06, 0x01, 0xb7, 0x00, 0x00, 0x81, 0x0f, 0x10, 0x21, 0x00, 0x00);
    // The count first, then two points: one lifts, one is kept.
    check2(BOTH(0x02, 0x81, 0x06, 0x01, 0xb7, 0x3b, 0x3c, 0x41, 0x0f, 0x10, 0x21, 0x3c, 0x3d),
           true, 262, 439, false, 271, 33);
}

static void test_shifted_frame_listing_one_finger_garbles_the_other(void)
{
    BOTH(0x00, 0x02, 0x81, 0x06, 0x01, 0xb7, 0x00, 0x00, 0x81, 0x0f, 0x10, 0x21, 0x00, 0x00);
    check2(BOTH(0x81, 0x06, 0x01, 0xb7, 0x3b, 0x3c, 0xff, 0xff, 0xff, 0xff),
           true, 262, 439, true, 271, 33);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[0].garbled);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[1].garbled);
    // 6 reads in a row without a finger release only that finger.
    for (int i = 1; i < SLATE_TOUCH_RELEASE_READS; i++) {
        BOTH(0x81, 0x06, 0x01, 0xb7, 0x3b, 0x3c, 0xff, 0xff, 0xff, 0xff);
    }
    TEST_ASSERT_TRUE(t.finger[0].held);
    TEST_ASSERT_FALSE(t.finger[1].held);
}

static void test_garbled_reads_hold_both_then_release_both(void)
{
    BOTH(TWO_HELD);
    for (int i = 1; i < SLATE_TOUCH_RELEASE_READS; i++) {
        check2(BOTH(0xff, 0xff, 0xff, 0x0b, 0x0c, 0x0c), true, 259, 445, true, 275, 27);
    }
    check2(BOTH(0xff, 0xff, 0xff, 0x0b, 0x0c, 0x0c), false, 259, 445, false, 275, 27);
}

static void test_garbled_never_starts_a_second_press(void)
{
    contact(100, 200);
    // A shifted frame cannot start finger 1.
    BOTH(0x80, 0xfb, 0x11, 0x2a, 0x32, 0x33);
    TEST_ASSERT_FALSE(t.finger[1].held);
    TEST_ASSERT_FALSE(feed_both((const uint8_t[]){ 0xff, 0xff, 0xff }, 3).finger[1].pressed);
}

static void test_bogus_second_points_are_ignored(void)
{
    // Frames that restart in the middle.
    check2(BOTH(0x00, 0x02, 0x81, 0x00, 0x00, 0x33, 0x00, 0x02, 0x81, 0x00, 0x00, 0x33, 0x1e, 0x1f),
           true, 256, 51, false, 0, 0);
    lift();
    check2(BOTH(0x00, 0x02, 0x81, 0x02, 0x00, 0x00, 0x02, 0x81, 0x02, 0x00, 0x21, 0x1b, 0x1c, 0x81),
           true, 258, 0, false, 0, 0);
    lift();
    // 00 01 ...: a second slot with a count of one is not read.
    check2(BOTH(0x00, 0x01, 0x00, 0xfe, 0x00, 0x3c, 0x26, 0x27, 0xff, 0xff, 0x00, 0x00, 0x02, 0x80),
           true, 254, 60, false, 0, 0);
    lift();
    // Ids seen on bogus points: 2, 3, 6, 8, b, c, and the first point's own.
    static const uint8_t ids[] = { 2, 3, 6, 8, 0x0b, 0x0c, 0 };
    for (size_t i = 0; i < sizeof(ids); i++) {
        const uint8_t ev = (uint8_t)(i % 2 ? 0x00 : 0x80);   // down and contact
        check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, ev, 0x13, (uint8_t)(ids[i] << 4), 0x1b, 0x17, 0x18),
               true, 259, 445, false, 0, 0);
        lift();
    }
    // The first point's own id as a lift, too.
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x41, 0x13, 0x00, 0x1b, 0x17, 0x18),
           true, 259, 445, false, 0, 0);
}

static void test_bogus_second_point_never_moves_or_releases_a_press(void)
{
    BOTH(TWO_HELD);
    // Id 8 near finger 1: finger 1 stays where it was (and counts as missing once).
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x80, 0x20, 0x80, 0x30, 0x17, 0x18),
           true, 259, 445, true, 275, 27);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[1].missing);
    BOTH(TWO_HELD);
    // A lift for finger 1 out of range, or at the first point's own position, is not believed.
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x4f, 0xff, 0x10, 0x1b, 0x17, 0x18),
           true, 259, 445, true, 275, 27);
    BOTH(TWO_HELD);
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x41, 0x03, 0x11, 0xbd, 0x17, 0x18),
           true, 259, 445, true, 275, 27);
    // Back to a good second point: the count starts over.
    BOTH(TWO_HELD);
    TEST_ASSERT_EQUAL_UINT8(0, t.finger[1].missing);
}

static void test_bad_first_point_makes_the_frame_garbled(void)
{
    BOTH(TWO_HELD);
    // First point with id 5, second one fine: nothing is believed.
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x05, 0xbd, 0x16, 0x17, 0x81, 0x13, 0x10, 0x1b, 0x17, 0x18),
           true, 259, 445, true, 275, 27);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[0].garbled);
    TEST_ASSERT_EQUAL_UINT8(1, t.finger[1].garbled);
    // Out of range first point.
    BOTH(0x00, 0x02, 0x83, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x81, 0x13, 0x10, 0x1b, 0x17, 0x18);
    TEST_ASSERT_EQUAL_UINT8(2, t.finger[0].garbled);
    // A first lift needs no range (as before), but still a valid id.
    check2(BOTH(0x00, 0x01, 0x4f, 0xff, 0x00, 0x00, 0x16, 0x17), false, 259, 445, true, 275, 27);
}

static void test_missing_finger_is_released_after_two_clean_reads(void)
{
    BOTH(TWO_HELD);
    // Only id 0 listed: finger 1 is kept once, released at the second read in a row.
    check2(BOTH(0x00, 0x01, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17), true, 259, 445, true, 275, 27);
    check2(BOTH(0x00, 0x01, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17), true, 259, 445, false, 275, 27);
    // Listed again in between: the count starts over, and the point right after a miss is not used.
    BOTH(TWO_HELD);
    BOTH(0x00, 0x01, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17);
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x80, 0x40, 0x10, 0x50, 0x17, 0x18),
           true, 259, 445, true, 275, 27);
    check2(BOTH(0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x80, 0x41, 0x10, 0x51, 0x17, 0x18),
           true, 259, 445, true, 0x41, 0x51);
    BOTH(0x00, 0x01, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17);
    TEST_ASSERT_TRUE(t.finger[1].held);
}

static void test_missing_both_fingers_in_a_lone_id_swap(void)
{
    // The first finger is held, then only id 1 is read: the first is released after two reads.
    contact(100, 200);
    BOTH(0x00, 0x01, 0x80, 0xfa, 0x11, 0x29, 0x32, 0x33);
    TEST_ASSERT_TRUE(t.finger[0].held);
    check2(BOTH(0x00, 0x01, 0x80, 0xfa, 0x11, 0x29, 0x32, 0x33), false, 100, 200, true, 250, 297);
}

static void test_short_read_has_no_second_point(void)
{
    uint8_t buf[14] = { 0x00, 0x02, 0x81, 0x03, 0x01, 0xbd, 0x16, 0x17, 0x81, 0x13, 0x10, 0x1b, 0x17, 0x18 };
    slate_touch_result_t r = slate_touch_feed(&t, buf, 12, true);
    check2(r, true, 259, 445, false, 0, 0);
}

// One read with both points: ev, x, y for each (ids 0 and 1), in the given slot order.
static slate_touch_result_t pair(int ev0, int x0, int y0, int ev1, int x1, int y1, bool swap)
{
    const uint8_t a[6] = { (uint8_t)(ev0 << 6 | x0 >> 8), (uint8_t)x0, (uint8_t)(0x00 | y0 >> 8), (uint8_t)y0, 1, 2 };
    const uint8_t b[6] = { (uint8_t)(ev1 << 6 | x1 >> 8), (uint8_t)x1, (uint8_t)(0x10 | y1 >> 8), (uint8_t)y1, 3, 4 };
    uint8_t buf[14] = { 0, 2 };
    memcpy(buf + 2, swap ? b : a, 6);
    memcpy(buf + 8, swap ? a : b, 6);
    return slate_touch_feed(&t, buf, sizeof(buf), true);
}

static void test_simultaneous_taps_replay(void)
{
    int presses[2] = { 0, 0 };
    bool was[2] = { false, false };
    for (int tap = 0; tap < 15; tap++) {
        const bool swap = tap % 2;
        for (int i = 0; i < 4; i++) {
            slate_touch_result_t r;
            if (i == 0) {
                r = pair(0, 100 + tap, 100, 0, 200, 300 + tap, swap);   // both down in one read
            } else if (i == 2 && tap % 3 == 0) {
                r = garbled_both();
            } else {
                r = pair(2, 100 + tap, 100, 2, 200, 300 + tap, swap);
            }
            for (int f = 0; f < 2; f++) {
                TEST_ASSERT_TRUE(r.finger[f].pressed);
                if (!was[f]) {
                    presses[f]++;
                }
                was[f] = true;
            }
        }
        // They lift together, or one after the other.
        slate_touch_result_t r;
        if (tap % 2) {
            r = pair(1, 100, 100, 1, 200, 300, swap);
        } else {
            r = pair(1, 100, 100, 2, 200, 300, false);
            TEST_ASSERT_FALSE(r.finger[0].pressed);
            TEST_ASSERT_TRUE(r.finger[1].pressed);
            r = BOTH(0x00, 0x01, 0x40, 0xc8, 0x11, 0x2c, 0x00, 0x00);
        }
        TEST_ASSERT_FALSE(r.finger[0].pressed);
        TEST_ASSERT_FALSE(r.finger[1].pressed);
        was[0] = was[1] = false;
        garbled_both();   // nothing down between taps
    }
    TEST_ASSERT_EQUAL_INT(15, presses[0]);
    TEST_ASSERT_EQUAL_INT(15, presses[1]);
}

static void test_held_finger_plus_taps_replay(void)
{
    // Finger 0 is held for 80 reads (about 1.3 s) with garbled reads in runs;
    // finger 1 taps 6 times, as a second finger does (down, contact, lift).
    int presses1 = 0;
    bool was1 = false;
    uint32_t seed = 777;
    check2(pair(0, 156, 237, 1, 0, 0, false), true, 156, 237, false, 0, 0);   // id 1 lifts: no press
    for (int i = 0; i < 80; i++) {
        seed = seed * 1103515245u + 12345u;
        const int r = (int)((seed >> 16) % 100);
        const int tap_phase = i % 12;   // 0 down, 1..2 contact, 3 lift
        slate_touch_result_t s;
        if (tap_phase > 3) {
            s = r < 30 ? garbled_both() : BOTH(0x00, 0x01, 0x80, 0x9c, 0x00, 0xed, 0x00, 0x00);
            if (tap_phase == 4 || tap_phase == 5) {   // finger 1 is not listed; it was lifted
                s = BOTH(0x00, 0x01, 0x80, 0x9c, 0x00, 0xed, 0x00, 0x00);
            }
        } else {
            const int ev = tap_phase == 0 ? 0 : tap_phase == 3 ? 1 : 2;
            s = pair(2, 156, 237, ev, 270, 30, false);
        }
        TEST_ASSERT_TRUE(s.finger[0].pressed);
        if (s.finger[1].pressed && !was1) {
            presses1++;
        }
        was1 = s.finger[1].pressed;
    }
    TEST_ASSERT_EQUAL_INT(7, presses1);
    TEST_ASSERT_FALSE(was1);
    TEST_ASSERT_TRUE(t.finger[0].held);
}

static void test_quick_taps_with_id_1(void)
{
    int presses = 0;
    for (int tap = 0; tap < 15; tap++) {
        for (int i = 0; i < 3; i++) {
            const slate_touch_result_t r = i == 1 ? garbled_both()
                : BOTH(0x00, 0x01, 0x80, (uint8_t)(100 + tap), 0x10, 0xc8, 0x00, 0x00);
            if (r.finger[1].pressed && i == 0) {
                presses++;
            }
            TEST_ASSERT_FALSE(r.finger[0].pressed);
        }
        TEST_ASSERT_FALSE(BOTH(0x00, 0x01, 0x40, 0x64, 0x10, 0xc8, 0x00, 0x00).finger[1].pressed);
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
    RUN_TEST(test_two_fingers_held_by_id);
    RUN_TEST(test_one_finger_read_has_no_second);
    RUN_TEST(test_second_finger_taps_while_first_is_held);
    RUN_TEST(test_first_lifts_second_comes_alone_in_first_slot);
    RUN_TEST(test_both_lift_together);
    RUN_TEST(test_both_down_in_the_same_read);
    RUN_TEST(test_lone_finger_with_id_1);
    RUN_TEST(test_shifted_frame_with_two_fingers);
    RUN_TEST(test_shifted_frame_one_missing_two_fingers);
    RUN_TEST(test_shifted_frame_listing_one_finger_garbles_the_other);
    RUN_TEST(test_garbled_reads_hold_both_then_release_both);
    RUN_TEST(test_garbled_never_starts_a_second_press);
    RUN_TEST(test_bogus_second_points_are_ignored);
    RUN_TEST(test_bogus_second_point_never_moves_or_releases_a_press);
    RUN_TEST(test_bad_first_point_makes_the_frame_garbled);
    RUN_TEST(test_missing_finger_is_released_after_two_clean_reads);
    RUN_TEST(test_missing_both_fingers_in_a_lone_id_swap);
    RUN_TEST(test_short_read_has_no_second_point);
    RUN_TEST(test_simultaneous_taps_replay);
    RUN_TEST(test_held_finger_plus_taps_replay);
    RUN_TEST(test_quick_taps_with_id_1);
    RUN_TEST(test_poll_starts_fast_and_slows_after_linger);
    RUN_TEST(test_poll_pressed_read_is_fast_at_once_and_restarts_linger);
    RUN_TEST(test_poll_held_finger_stays_fast_and_wraparound);
    return UNITY_END();
}
