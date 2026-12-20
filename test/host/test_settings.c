#include <string.h>

#include "slate_settings.h"
#include "unity.h"

static slate_settings_t s;

void setUp(void) { slate_settings_defaults(&s); }
void tearDown(void) {}

static void test_defaults_are_valid(void)
{
    TEST_ASSERT_TRUE(slate_settings_is_valid(&s));
    TEST_ASSERT_EQUAL_UINT8(60, s.brightness);
    TEST_ASSERT_TRUE(s.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(15, s.auto_off_minutes);
    TEST_ASSERT_EQUAL_UINT8(SLATE_BATTERY_DISPLAY_ICON_PERCENT, s.battery_display);
    TEST_ASSERT_EQUAL_UINT8(55, s.timer_minutes);
    TEST_ASSERT_TRUE(s.timer_enabled);
    TEST_ASSERT_EQUAL_UINT8(4, s.player_count);
}

static void test_preset_defaults_per_player_count(void)
{
    for (uint8_t n = 1; n <= 4; n++) {
        const slate_preset_t *p = slate_settings_preset(&s, n);
        TEST_ASSERT_NOT_NULL(p);
        TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_LEFT_RIGHT, p->counting_mode);
        for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
            slate_player_t d;
            slate_player_default(&d, i);
            TEST_ASSERT_EQUAL_MEMORY(&d, &p->players[i], sizeof(d));
        }
    }
}

static void test_preset_lookup_rejects_bad_counts(void)
{
    TEST_ASSERT_NULL(slate_settings_preset(&s, 0));
    TEST_ASSERT_NULL(slate_settings_preset(&s, 5));
    TEST_ASSERT_EQUAL_PTR(&s.presets[0], slate_settings_preset(&s, 1));
    TEST_ASSERT_EQUAL_PTR(&s.presets[3], slate_settings_preset(&s, 4));
    slate_preset_t p = s.presets[0];
    slate_preset_defaults(&p, 0);
    slate_preset_defaults(&p, 5);
    TEST_ASSERT_EQUAL_MEMORY(&s.presets[0], &p, sizeof(p));
    TEST_ASSERT_FALSE(slate_settings_reset_preset(&s, 0));
    TEST_ASSERT_FALSE(slate_settings_reset_preset(&s, 5));
}

static void test_reset_preset_restores_only_that_mode(void)
{
    s.presets[1].counting_mode = SLATE_COUNT_BOTTOM_TOP;
    strcpy(s.presets[1].players[0].name, "Ann");
    s.presets[3].counting_mode = SLATE_COUNT_BOTTOM_TOP;
    TEST_ASSERT_TRUE(slate_settings_reset_preset(&s, 2));
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_LEFT_RIGHT, s.presets[1].counting_mode);
    TEST_ASSERT_EQUAL_STRING("", s.presets[1].players[0].name);
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_BOTTOM_TOP, s.presets[3].counting_mode);
}

static void test_validity_checks(void)
{
    slate_settings_t bad;
    bad = s; bad.auto_off_minutes = 7;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 4;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 100;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 95;           // too long now (a saved 95 loads as 90)
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 90;
    TEST_ASSERT_TRUE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 185;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 57;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.battery_display = 3;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.brightness = 0;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.brightness = 110;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.brightness = 65;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.player_count = 0;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.player_count = 5;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.player_count = 1;
    TEST_ASSERT_TRUE(slate_settings_is_valid(&bad));
    bad = s; bad.presets[0].counting_mode = SLATE_COUNT_MODE_COUNT;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; strcpy(bad.presets[3].players[3].name, " x");
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
}

static void auto_off_step(slate_settings_t *t, int dir)
{
    slate_settings_step_auto_off(t, dir);
}

static void test_step_auto_off_walks_every_choice_and_rolls_over(void)
{
    static const uint8_t order[] = { 5, 15, 30, 60, 90 };
    slate_settings_t t;
    slate_settings_defaults(&t);
    t.auto_off_enabled = false;                  // Off
    for (size_t i = 0; i < sizeof(order); i++) {
        auto_off_step(&t, 1);
        TEST_ASSERT_TRUE(t.auto_off_enabled);
        TEST_ASSERT_EQUAL_UINT8(order[i], t.auto_off_minutes);
        TEST_ASSERT_TRUE(slate_settings_is_valid(&t));
    }
    auto_off_step(&t, 1);                        // 90 + gives Off
    TEST_ASSERT_FALSE(t.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(90, t.auto_off_minutes);   // the minutes stay a valid choice
    TEST_ASSERT_TRUE(slate_settings_is_valid(&t));
    auto_off_step(&t, 1);                        // Off + gives 5
    TEST_ASSERT_TRUE(t.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(5, t.auto_off_minutes);
    auto_off_step(&t, -1);                       // 5 - gives Off
    TEST_ASSERT_FALSE(t.auto_off_enabled);
    auto_off_step(&t, -1);                       // Off - gives 90
    TEST_ASSERT_TRUE(t.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(90, t.auto_off_minutes);
    for (int i = 3; i >= 0; i--) {               // and down through the rest
        auto_off_step(&t, -1);
        TEST_ASSERT_EQUAL_UINT8(order[i], t.auto_off_minutes);
    }
}

static void test_step_auto_off_from_a_value_that_is_not_a_choice(void)
{
    slate_settings_t t;
    slate_settings_defaults(&t);
    t.auto_off_minutes = 12;
    auto_off_step(&t, 1);
    TEST_ASSERT_EQUAL_UINT8(15, t.auto_off_minutes);
    t.auto_off_minutes = 12;
    auto_off_step(&t, -1);
    TEST_ASSERT_EQUAL_UINT8(5, t.auto_off_minutes);
    t.auto_off_minutes = 200;
    auto_off_step(&t, 1);                        // past the last choice
    TEST_ASSERT_FALSE(t.auto_off_enabled);
    t.auto_off_enabled = true;
    t.auto_off_minutes = 0;
    auto_off_step(&t, -1);                       // below the first choice
    TEST_ASSERT_FALSE(t.auto_off_enabled);
}

// Values an older firmware saved (1, 2, 10, 20, 45) are no longer choices but still load,
// work as saved, and step to the next choice in the direction of the step.
static void test_old_auto_off_values_still_load_and_step_to_the_next_choice(void)
{
    static const uint8_t old[] = { 1, 2, 10, 20, 45 };
    static const uint8_t up[] = { 5, 5, 15, 30, 60 };
    static const uint8_t down[] = { 0, 0, 5, 15, 30 };   // 0: below the first choice, Off
    for (size_t i = 0; i < sizeof(old); i++) {
        slate_settings_t t, back;
        uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
        slate_settings_defaults(&t);
        t.auto_off_minutes = old[i];
        TEST_ASSERT_TRUE(slate_settings_is_valid(&t));
        const size_t n = slate_settings_encode(&t, buf, sizeof(buf));
        TEST_ASSERT_TRUE(n > 0);
        TEST_ASSERT_EQUAL_INT(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
        TEST_ASSERT_TRUE(back.auto_off_enabled);
        TEST_ASSERT_EQUAL_UINT8(old[i], back.auto_off_minutes);
        slate_settings_t u = back;
        slate_settings_step_auto_off(&u, 1);
        TEST_ASSERT_TRUE(u.auto_off_enabled);
        TEST_ASSERT_EQUAL_UINT8(up[i], u.auto_off_minutes);
        u = back;
        slate_settings_step_auto_off(&u, -1);
        if (down[i] == 0) {
            TEST_ASSERT_FALSE(u.auto_off_enabled);
        } else {
            TEST_ASSERT_TRUE(u.auto_off_enabled);
            TEST_ASSERT_EQUAL_UINT8(down[i], u.auto_off_minutes);
        }
    }
}

static void test_step_auto_off_zero_changes_nothing(void)
{
    slate_settings_t t, before;
    slate_settings_defaults(&t);
    before = t;
    auto_off_step(&t, 0);
    TEST_ASSERT_EQUAL_MEMORY(&before, &t, sizeof(t));
    t.auto_off_enabled = false;
    before = t;
    auto_off_step(&t, 0);
    TEST_ASSERT_EQUAL_MEMORY(&before, &t, sizeof(t));
}

static void test_brightness_keeps_its_ends_and_the_timer_length_rolls_over(void)
{
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_brightness(10, -1));
    TEST_ASSERT_EQUAL_UINT8(100, slate_settings_step_brightness(100, 1));
    TEST_ASSERT_EQUAL_UINT8(90, slate_settings_step_timer(5, -1));    // - at the shortest: the longest
    TEST_ASSERT_EQUAL_UINT8(5, slate_settings_step_timer(90, 1));     // + at the longest: the shortest
    TEST_ASSERT_EQUAL_UINT8(85, slate_settings_step_timer(90, -1));
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_timer(5, 1));
    // Every length 5..90 is visited once going up, and the stepper never leaves the range.
    uint8_t m = 5;
    for (int i = 0; i < 18; i++) {
        TEST_ASSERT_EQUAL_UINT8(5 * (i + 1), m);
        m = slate_settings_step_timer(m, 1);
    }
    TEST_ASSERT_EQUAL_UINT8(5, m);
}

static void reseal(uint8_t *buf, size_t n);

// A saved 95 (the old longest length) must not lose the whole blob: it loads as 90,
// names and every other setting kept. Both versions of the format.
static void test_a_saved_timer_length_of_95_loads_as_90(void)
{
    slate_settings_t t, back;
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    slate_settings_defaults(&t);
    strcpy(t.presets[3].players[0].name, "Bix");
    t.auto_off_minutes = 45;
    t.names_shown = false;
    const size_t n = slate_settings_encode(&t, buf, sizeof(buf));
    buf[9] = 95;                                  // timer_minutes
    reseal(buf, n);
    TEST_ASSERT_EQUAL_INT(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
    TEST_ASSERT_EQUAL_UINT8(90, back.timer_minutes);
    TEST_ASSERT_EQUAL_STRING("Bix", back.presets[3].players[0].name);
    TEST_ASSERT_EQUAL_UINT8(45, back.auto_off_minutes);
    TEST_ASSERT_FALSE(back.names_shown);
    TEST_ASSERT_TRUE(slate_settings_is_valid(&back));
    buf[9] = 100;                                 // anything else beyond the longest stays invalid
    reseal(buf, n);
    TEST_ASSERT_EQUAL_INT(SLATE_STATE_ERR_INVALID, slate_settings_decode(buf, n, &back));
}

static void test_auto_off_90_minutes_is_saved_and_loaded(void)
{
    slate_settings_t t, back;
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    slate_settings_defaults(&t);
    t.auto_off_minutes = 90;
    size_t n = slate_settings_encode(&t, buf, sizeof(buf));
    TEST_ASSERT_TRUE(n > 0);
    slate_settings_defaults(&back);
    TEST_ASSERT_EQUAL_INT(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
    TEST_ASSERT_TRUE(back.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(90, back.auto_off_minutes);
    t.auto_off_enabled = false;                  // Off keeps its minutes and loads as Off
    n = slate_settings_encode(&t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_INT(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
    TEST_ASSERT_FALSE(back.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(90, back.auto_off_minutes);
}

static void test_step_timer_and_brightness(void)
{
    TEST_ASSERT_EQUAL_UINT8(60, slate_settings_step_timer(55, 1));
    TEST_ASSERT_EQUAL_UINT8(50, slate_settings_step_timer(55, -1));
    TEST_ASSERT_EQUAL_UINT8(55, slate_settings_step_timer(55, 0));
    TEST_ASSERT_EQUAL_UINT8(70, slate_settings_step_brightness(60, 1));
    TEST_ASSERT_EQUAL_UINT8(50, slate_settings_step_brightness(60, -1));
    TEST_ASSERT_EQUAL_UINT8(60, slate_settings_step_brightness(60, 0));
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_brightness(10, -1));
    TEST_ASSERT_EQUAL_UINT8(100, slate_settings_step_brightness(100, 1));
}

static void test_timer_quick_choices_are_valid_lengths(void)
{
    slate_settings_t t;
    slate_settings_defaults(&t);
    TEST_ASSERT_EQUAL_UINT8(55, SLATE_TIMER_QUICK[0]);
    TEST_ASSERT_EQUAL_UINT8(75, SLATE_TIMER_QUICK[1]);
    for (int i = 0; i < SLATE_TIMER_QUICK_COUNT; i++) {
        t.timer_minutes = SLATE_TIMER_QUICK[i];
        TEST_ASSERT_TRUE(slate_settings_is_valid(&t));
        // Stepping from the neighbor reaches the same value.
        TEST_ASSERT_EQUAL_UINT8(SLATE_TIMER_QUICK[i], slate_settings_step_timer((uint8_t)(SLATE_TIMER_QUICK[i] - 5), 1));
        TEST_ASSERT_EQUAL_INT(i, slate_settings_timer_quick_index(SLATE_TIMER_QUICK[i]));
    }
    TEST_ASSERT_EQUAL_INT(-1, slate_settings_timer_quick_index(60));
    TEST_ASSERT_EQUAL_INT(-1, slate_settings_timer_quick_index(0));
}

static void customize(void)
{
    s.brightness = 100;
    s.auto_off_enabled = false;
    s.auto_off_minutes = 30;
    s.battery_display = SLATE_BATTERY_DISPLAY_OFF;
    s.timer_minutes = 90;
    s.timer_enabled = false;
    s.player_count = 3;
    s.names_shown = false;
    s.facing_2p = SLATE_FACING_SAME;
    s.presets[3].counting_mode = SLATE_COUNT_BOTTOM_TOP;
    strcpy(s.presets[3].players[2].name, "Seventeen chars!!");   // truncated below
    s.presets[3].players[2].name[SLATE_NAME_MAX] = '\0';
    memset(s.presets[3].players[2].icons, SLATE_ICON_NONE, SLATE_ICON_PICKS);
    s.presets[3].players[2].bg = 0x123456;
    s.presets[3].players[2].text = 0xABCDEF;
    slate_player_icon_toggle(&s.presets[1].players[0], SLATE_ICON_CUNNING);
    strcpy(s.presets[1].players[1].name, "Ann");
}

static void test_encode_decode_round_trip(void)
{
    customize();
    TEST_ASSERT_TRUE(slate_settings_is_valid(&s));
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(422, n);
    TEST_ASSERT_EQUAL_MEMORY("OSST", buf, 4);
    TEST_ASSERT_EQUAL_UINT8(4, buf[4]);
    slate_settings_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &out));
    TEST_ASSERT_EQUAL_MEMORY(&s, &out, sizeof(s));
    // Spot-check the layout: globals, then preset 0.
    TEST_ASSERT_EQUAL_UINT8(100, buf[5]);
    TEST_ASSERT_EQUAL_UINT8(0, buf[6]);
    TEST_ASSERT_EQUAL_UINT8(30, buf[7]);
    TEST_ASSERT_EQUAL_UINT8(90, buf[9]);                            // timer (no hold step byte)
    TEST_ASSERT_EQUAL_UINT8(3, buf[11]);
    TEST_ASSERT_EQUAL_UINT8(0, buf[12]);                            // names_shown
    TEST_ASSERT_EQUAL_UINT8(SLATE_FACING_SAME, buf[13]);            // facing_2p
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_LEFT_RIGHT, buf[14]);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_VIGILANCE, buf[15 + 16]);      // P1 first icon
    TEST_ASSERT_EQUAL_HEX8(0x3B, buf[15 + 19]);                     // P1 bg R
    TEST_ASSERT_EQUAL_HEX8(0xFF, buf[15 + 22]);                     // P1 text R
}

static void test_defaults_round_trip(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    slate_settings_t out;
    memset(&out, 0xAA, sizeof(out));
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &out));
    TEST_ASSERT_EQUAL_MEMORY(&s, &out, sizeof(s));
}

static void test_encode_rejects_small_buffer(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    TEST_ASSERT_EQUAL(0, slate_settings_encode(&s, buf, 420));
}

static slate_state_result_t decode(const uint8_t *buf, size_t len)
{
    slate_settings_t out;
    memset(&out, 0x5A, sizeof(out));
    slate_settings_t before = out;
    slate_state_result_t r = slate_settings_decode(buf, len, &out);
    if (r != SLATE_STATE_OK) {
        TEST_ASSERT_EQUAL_MEMORY(&before, &out, sizeof(out));
    }
    return r;
}

static void reseal(uint8_t *buf, size_t n)
{
    uint32_t crc = slate_crc32(buf, n - 4);
    for (int i = 0; i < 4; i++) {
        buf[n - 4 + (size_t)i] = (uint8_t)(crc >> (8 * i));
    }
}

static void test_decode_rejects_truncated_input_at_every_length(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    for (size_t len = 0; len < n; len++) {
        slate_state_result_t r = decode(buf, len);
        TEST_ASSERT_TRUE(r == SLATE_STATE_ERR_SIZE);
    }
    uint8_t big[SLATE_SETTINGS_ENCODED_MAX + 1];
    memcpy(big, buf, n);
    big[n] = 0;
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(big, n + 1));
}

static void test_decode_rejects_the_old_size_with_a_hold_step_byte(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX + 1];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(422, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(buf, n + 1));   // 423 bytes: no layout has it
}

static void test_decode_rejects_bad_magic_and_wrong_versions(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    uint8_t copy[SLATE_SETTINGS_ENCODED_MAX];
    memcpy(copy, buf, n);
    copy[0] = 'X';
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_MAGIC, decode(copy, n));
    for (int v = 0; v < 256; v++) {
        if (v == 2 || v == 3 || v == 4) {   // the versions that load; version 1 (the life-total layout) is rejected
            continue;
        }
        memcpy(copy, buf, n);
        copy[4] = (uint8_t)v;
        TEST_ASSERT_EQUAL(SLATE_STATE_ERR_VERSION, decode(copy, n));
    }
}

static void test_decode_rejects_every_single_bit_flip(void)
{
    customize();
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    for (size_t i = 5; i < n; i++) {
        for (int bit = 0; bit < 8; bit++) {
            uint8_t copy[SLATE_SETTINGS_ENCODED_MAX];
            memcpy(copy, buf, n);
            copy[i] ^= (uint8_t)(1u << bit);
            TEST_ASSERT_EQUAL(SLATE_STATE_ERR_CRC, decode(copy, n));
        }
    }
}

static void expect_invalid_with_byte(size_t offset, uint8_t value)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[offset] = value;
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_invalid_fields_with_a_valid_crc(void)
{
    expect_invalid_with_byte(5, 0);     // brightness
    expect_invalid_with_byte(6, 2);     // auto_off_enabled
    expect_invalid_with_byte(7, 7);     // auto_off_minutes
    expect_invalid_with_byte(8, 3);     // battery_display
    expect_invalid_with_byte(9, 4);     // timer_minutes
    expect_invalid_with_byte(10, 2);    // timer_enabled
    expect_invalid_with_byte(11, 0);    // player_count
    expect_invalid_with_byte(12, 2);    // names_shown
    expect_invalid_with_byte(13, 2);    // facing_2p
    expect_invalid_with_byte(13, 255);
    expect_invalid_with_byte(14, 2);                // counting mode of preset 0
    expect_invalid_with_byte(15, ' ');              // leading space in a name
    expect_invalid_with_byte(15 + 16, 6);           // icon out of range
    expect_invalid_with_byte(15 + 16, SLATE_ICON_NONE);   // first pick empty but the second is set
    expect_invalid_with_byte(15 + 25 * 2 + 3, '\n');      // control char in a name
}

static void test_decode_rejects_repeated_icons(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[15 + 17] = buf[15 + 16];    // P1 picks the same icon twice
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_dirty_name_padding(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[15] = 'A';
    buf[15 + 5] = 'B';      // bytes after the NUL must be zero
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

// Real bytes of a version 2 blob, written by the firmware before names could be
// turned off (git 71b6741, slate_settings_encode at that commit) from: brightness
// 40, auto-off Off with 30 min kept, battery Icon, timer 75 min and off, two
// players; the 2P preset counting bottom/top, P1 "Grand Admiral Th" with
// heroism and cunning on a custom background and yellow text, P2 "Bix"; the 4P
// preset's P3 "WWWWWWWWWWWWWWWW" on green with white text.
static const uint8_t V2_BLOB[420] = {
0x4F, 0x53, 0x53, 0x54, 0x02, 0x28, 0x00, 0x1E, 0x01, 0x4B, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xFF,
0x3B, 0x8F, 0xC9, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0xFF, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x7A, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
0x05, 0xFF, 0x00, 0x00, 0x00, 0xE8, 0xC0, 0x4A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04, 0xFF, 0xC8, 0x37, 0x2D, 0xFF, 0xFF,
0xFF, 0x01, 0x47, 0x72, 0x61, 0x6E, 0x64, 0x20, 0x41, 0x64, 0x6D, 0x69, 0x72, 0x61, 0x6C, 0x20,
0x54, 0x68, 0x05, 0x03, 0xFF, 0x12, 0x34, 0x56, 0xE8, 0xC0, 0x4A, 0x42, 0x69, 0x78, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0xFF, 0x00, 0x00,
0x00, 0x3F, 0xC0, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x03, 0x05, 0xFF, 0x00, 0x00, 0x00, 0xE8, 0xC0, 0x4A, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04, 0xFF,
0xC8, 0x37, 0x2D, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xFF, 0x3B, 0x8F, 0xC9, 0xFF, 0xFF, 0xFF,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x01, 0x04, 0xFF, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x05, 0xFF, 0x00, 0x00, 0x00, 0xE8,
0xC0, 0x4A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x02, 0x04, 0xFF, 0xC8, 0x37, 0x2D, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xFF, 0x3B,
0x8F, 0xC9, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0xFF, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x7A, 0x57, 0x57,
0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x03, 0x05,
0xFF, 0x22, 0xA0, 0x5A, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04, 0xFF, 0xC8, 0x37, 0x2D, 0xFF, 0xFF, 0xFF,
0x5F, 0x5E, 0xC7, 0x8D,
};

static void test_a_version_2_blob_loads_with_names_on_and_nothing_lost(void)
{
    slate_settings_t out;
    memset(&out, 0xAA, sizeof(out));
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(V2_BLOB, sizeof(V2_BLOB), &out));
    TEST_ASSERT_TRUE(out.names_shown);
    TEST_ASSERT_EQUAL_UINT8(40, out.brightness);
    TEST_ASSERT_FALSE(out.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(30, out.auto_off_minutes);
    TEST_ASSERT_EQUAL_UINT8(SLATE_BATTERY_DISPLAY_ICON, out.battery_display);
    TEST_ASSERT_EQUAL_UINT8(75, out.timer_minutes);
    TEST_ASSERT_FALSE(out.timer_enabled);
    TEST_ASSERT_EQUAL_UINT8(2, out.player_count);
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_BOTTOM_TOP, out.presets[1].counting_mode);
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_LEFT_RIGHT, out.presets[0].counting_mode);
    TEST_ASSERT_EQUAL_STRING("Grand Admiral Th", out.presets[1].players[0].name);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_HEROISM, out.presets[1].players[0].icons[0]);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_CUNNING, out.presets[1].players[0].icons[1]);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_NONE, out.presets[1].players[0].icons[2]);
    TEST_ASSERT_EQUAL_HEX32(0x123456, out.presets[1].players[0].bg);
    TEST_ASSERT_EQUAL_HEX32(0xE8C04A, out.presets[1].players[0].text);
    TEST_ASSERT_EQUAL_STRING("Bix", out.presets[1].players[1].name);
    TEST_ASSERT_EQUAL_STRING("WWWWWWWWWWWWWWWW", out.presets[3].players[2].name);
    TEST_ASSERT_EQUAL_HEX32(0x22A05A, out.presets[3].players[2].bg);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, out.presets[3].players[2].text);
    // The untouched seats are the defaults, as they were saved.
    slate_settings_t dflt;
    slate_settings_defaults(&dflt);
    TEST_ASSERT_EQUAL_MEMORY(&dflt.presets[0], &out.presets[0], sizeof(out.presets[0]));
    // Saving it again writes version 4 and loads back the same.
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    const size_t n = slate_settings_encode(&out, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(422, n);
    slate_settings_t again;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &again));
    TEST_ASSERT_EQUAL_MEMORY(&out, &again, sizeof(out));
}

static void test_version_2_is_checked_like_version_3(void)
{
    uint8_t buf[sizeof(V2_BLOB)];
    memcpy(buf, V2_BLOB, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(buf, sizeof(buf) - 1));
    uint8_t longer[sizeof(V2_BLOB) + 1];
    memcpy(longer, V2_BLOB, sizeof(V2_BLOB));
    longer[sizeof(V2_BLOB)] = 0;
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(longer, sizeof(longer)));
    buf[6] ^= 1;                                          // a flipped bit: the CRC catches it
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_CRC, decode(buf, sizeof(buf)));
    memcpy(buf, V2_BLOB, sizeof(buf));
    buf[6] = 2;                                           // auto_off_enabled out of range, sealed
    reseal(buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, sizeof(buf)));
}

// Real bytes of a version 3 blob, written by the firmware before the 2P facing option
// (git 937033e, slate_settings_encode at that commit): the V2 settings above but with
// the timer at 90 min and Names Off.
static const uint8_t V3_BLOB[421] = {
0x4F, 0x53, 0x53, 0x54, 0x03, 0x28, 0x00, 0x1E, 0x01, 0x5A, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05,
0xFF, 0x3B, 0x8F, 0xC9, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0xFF, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x7A,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x03, 0x05, 0xFF, 0x00, 0x00, 0x00, 0xE8, 0xC0, 0x4A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04, 0xFF, 0xC8, 0x37, 0x2D, 0xFF,
0xFF, 0xFF, 0x01, 0x47, 0x72, 0x61, 0x6E, 0x64, 0x20, 0x41, 0x64, 0x6D, 0x69, 0x72, 0x61, 0x6C,
0x20, 0x54, 0x68, 0x05, 0x03, 0xFF, 0x12, 0x34, 0x56, 0xE8, 0xC0, 0x4A, 0x42, 0x69, 0x78, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0xFF, 0x00,
0x00, 0x00, 0x3F, 0xC0, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x05, 0xFF, 0x00, 0x00, 0x00, 0xE8, 0xC0, 0x4A, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04,
0xFF, 0xC8, 0x37, 0x2D, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xFF, 0x3B, 0x8F, 0xC9, 0xFF, 0xFF,
0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x01, 0x04, 0xFF, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x7A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x05, 0xFF, 0x00, 0x00, 0x00,
0xE8, 0xC0, 0x4A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x02, 0x04, 0xFF, 0xC8, 0x37, 0x2D, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xFF,
0x3B, 0x8F, 0xC9, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0xFF, 0x00, 0x00, 0x00, 0x3F, 0xC0, 0x7A, 0x57,
0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x57, 0x03,
0x05, 0xFF, 0x22, 0xA0, 0x5A, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x04, 0xFF, 0xC8, 0x37, 0x2D, 0xFF, 0xFF,
0xFF, 0xC0, 0x9F, 0x88, 0xD9,
};

static void test_a_version_3_blob_loads_with_facing_opposite_and_nothing_lost(void)
{
    slate_settings_t out;
    memset(&out, 0xAA, sizeof(out));
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(V3_BLOB, sizeof(V3_BLOB), &out));
    TEST_ASSERT_EQUAL_UINT8(SLATE_FACING_OPPOSITE, out.facing_2p);
    TEST_ASSERT_FALSE(out.names_shown);
    TEST_ASSERT_EQUAL_UINT8(40, out.brightness);
    TEST_ASSERT_FALSE(out.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(30, out.auto_off_minutes);
    TEST_ASSERT_EQUAL_UINT8(90, out.timer_minutes);
    TEST_ASSERT_EQUAL_UINT8(2, out.player_count);
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_BOTTOM_TOP, out.presets[1].counting_mode);
    TEST_ASSERT_EQUAL_STRING("Grand Admiral Th", out.presets[1].players[0].name);
    TEST_ASSERT_EQUAL_STRING("Bix", out.presets[1].players[1].name);
    TEST_ASSERT_EQUAL_STRING("WWWWWWWWWWWWWWWW", out.presets[3].players[2].name);
    TEST_ASSERT_EQUAL_HEX32(0x123456, out.presets[1].players[0].bg);
    TEST_ASSERT_EQUAL_HEX32(0x22A05A, out.presets[3].players[2].bg);
    // Saving it again writes version 4 and loads back the same.
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    const size_t n = slate_settings_encode(&out, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(422, n);
    slate_settings_t again;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &again));
    TEST_ASSERT_EQUAL_MEMORY(&out, &again, sizeof(out));
}

static void test_version_3_is_checked_like_version_4(void)
{
    uint8_t buf[sizeof(V3_BLOB)];
    memcpy(buf, V3_BLOB, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(buf, sizeof(buf) - 1));
    uint8_t longer[sizeof(V3_BLOB) + 1];
    memcpy(longer, V3_BLOB, sizeof(V3_BLOB));
    longer[sizeof(V3_BLOB)] = 0;
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(longer, sizeof(longer)));
    buf[6] ^= 1;
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_CRC, decode(buf, sizeof(buf)));
    memcpy(buf, V3_BLOB, sizeof(buf));
    buf[12] = 2;                                          // names_shown out of range, sealed
    reseal(buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, sizeof(buf)));
}

static void test_facing_round_trips_and_defaults_to_opposite(void)
{
    slate_settings_t t, back;
    slate_settings_defaults(&t);
    TEST_ASSERT_EQUAL_UINT8(SLATE_FACING_OPPOSITE, t.facing_2p);
    t.facing_2p = SLATE_FACING_SAME;
    TEST_ASSERT_TRUE(slate_settings_is_valid(&t));
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    const size_t n = slate_settings_encode(&t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
    TEST_ASSERT_EQUAL_UINT8(SLATE_FACING_SAME, back.facing_2p);
    t.facing_2p = SLATE_FACING_COUNT;                     // not a facing
    TEST_ASSERT_FALSE(slate_settings_is_valid(&t));
}

static void test_names_off_round_trips_and_defaults_to_on(void)
{
    slate_settings_t t, back;
    slate_settings_defaults(&t);
    TEST_ASSERT_TRUE(t.names_shown);
    t.names_shown = false;
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    const size_t n = slate_settings_encode(&t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
    TEST_ASSERT_FALSE(back.names_shown);
    t.names_shown = true;
    slate_settings_encode(&t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &back));
    TEST_ASSERT_TRUE(back.names_shown);
}

static void test_full_length_name_round_trips(void)
{
    memcpy(s.presets[0].players[0].name, "abcdefghijklmnop", 16);
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    slate_settings_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &out));
    TEST_ASSERT_EQUAL_STRING("abcdefghijklmnop", out.presets[0].players[0].name);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_defaults_are_valid);
    RUN_TEST(test_preset_defaults_per_player_count);
    RUN_TEST(test_preset_lookup_rejects_bad_counts);
    RUN_TEST(test_reset_preset_restores_only_that_mode);
    RUN_TEST(test_validity_checks);
    RUN_TEST(test_step_auto_off_walks_every_choice_and_rolls_over);
    RUN_TEST(test_step_auto_off_from_a_value_that_is_not_a_choice);
    RUN_TEST(test_old_auto_off_values_still_load_and_step_to_the_next_choice);
    RUN_TEST(test_step_auto_off_zero_changes_nothing);
    RUN_TEST(test_timer_quick_choices_are_valid_lengths);
    RUN_TEST(test_brightness_keeps_its_ends_and_the_timer_length_rolls_over);
    RUN_TEST(test_a_saved_timer_length_of_95_loads_as_90);
    RUN_TEST(test_auto_off_90_minutes_is_saved_and_loaded);
    RUN_TEST(test_step_timer_and_brightness);
    RUN_TEST(test_encode_decode_round_trip);
    RUN_TEST(test_defaults_round_trip);
    RUN_TEST(test_encode_rejects_small_buffer);
    RUN_TEST(test_decode_rejects_truncated_input_at_every_length);
    RUN_TEST(test_decode_rejects_the_old_size_with_a_hold_step_byte);
    RUN_TEST(test_decode_rejects_bad_magic_and_wrong_versions);
    RUN_TEST(test_decode_rejects_every_single_bit_flip);
    RUN_TEST(test_decode_rejects_invalid_fields_with_a_valid_crc);
    RUN_TEST(test_decode_rejects_dirty_name_padding);
    RUN_TEST(test_decode_rejects_repeated_icons);
    RUN_TEST(test_full_length_name_round_trips);
    RUN_TEST(test_a_version_2_blob_loads_with_names_on_and_nothing_lost);
    RUN_TEST(test_version_2_is_checked_like_version_3);
    RUN_TEST(test_a_version_3_blob_loads_with_facing_opposite_and_nothing_lost);
    RUN_TEST(test_version_3_is_checked_like_version_4);
    RUN_TEST(test_facing_round_trips_and_defaults_to_opposite);
    RUN_TEST(test_names_off_round_trips_and_defaults_to_on);
    return UNITY_END();
}
