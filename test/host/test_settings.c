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
    TEST_ASSERT_EQUAL_UINT8(10, s.auto_off_minutes);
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
    bad = s; bad.timer_minutes = 95;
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
    static const uint8_t order[] = { 1, 2, 5, 10, 15, 20, 30, 45, 60, 90 };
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
    auto_off_step(&t, 1);                        // Off + gives 1
    TEST_ASSERT_TRUE(t.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(1, t.auto_off_minutes);
    auto_off_step(&t, -1);                       // 1 - gives Off
    TEST_ASSERT_FALSE(t.auto_off_enabled);
    auto_off_step(&t, -1);                       // Off - gives 90
    TEST_ASSERT_TRUE(t.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(90, t.auto_off_minutes);
    for (int i = 8; i >= 0; i--) {               // and down through the rest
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
    TEST_ASSERT_EQUAL_UINT8(10, t.auto_off_minutes);
    t.auto_off_minutes = 200;
    auto_off_step(&t, 1);                        // past the last choice
    TEST_ASSERT_FALSE(t.auto_off_enabled);
    t.auto_off_enabled = true;
    t.auto_off_minutes = 0;
    auto_off_step(&t, -1);                       // below the first choice
    TEST_ASSERT_FALSE(t.auto_off_enabled);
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

static void test_brightness_and_timer_keep_their_ends(void)
{
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_brightness(10, -1));
    TEST_ASSERT_EQUAL_UINT8(100, slate_settings_step_brightness(100, 1));
    TEST_ASSERT_EQUAL_UINT8(5, slate_settings_step_timer(5, -1));
    TEST_ASSERT_EQUAL_UINT8(95, slate_settings_step_timer(95, 1));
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
    TEST_ASSERT_EQUAL_UINT8(5, slate_settings_step_timer(5, -1));
    TEST_ASSERT_EQUAL_UINT8(95, slate_settings_step_timer(95, 1));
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
    TEST_ASSERT_EQUAL(420, n);
    TEST_ASSERT_EQUAL_MEMORY("OSST", buf, 4);
    slate_settings_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &out));
    TEST_ASSERT_EQUAL_MEMORY(&s, &out, sizeof(s));
    // Spot-check the layout: globals, then preset 0.
    TEST_ASSERT_EQUAL_UINT8(100, buf[5]);
    TEST_ASSERT_EQUAL_UINT8(0, buf[6]);
    TEST_ASSERT_EQUAL_UINT8(30, buf[7]);
    TEST_ASSERT_EQUAL_UINT8(90, buf[9]);                            // timer (no hold step byte)
    TEST_ASSERT_EQUAL_UINT8(3, buf[11]);
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_LEFT_RIGHT, buf[12]);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_VIGILANCE, buf[13 + 16]);      // P1 first icon
    TEST_ASSERT_EQUAL_HEX8(0x3B, buf[13 + 19]);                     // P1 bg R
    TEST_ASSERT_EQUAL_HEX8(0xFF, buf[13 + 22]);                     // P1 text R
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
    TEST_ASSERT_EQUAL(0, slate_settings_encode(&s, buf, 419));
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
    TEST_ASSERT_EQUAL(420, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(buf, n + 1));   // 421 bytes: the layout with repeat_step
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
        if (v == 2) {   // SETTINGS_VERSION; version 1 (old per-seat defaults) is rejected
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
    expect_invalid_with_byte(12, 2);                // counting mode of preset 0
    expect_invalid_with_byte(13, ' ');              // leading space in a name
    expect_invalid_with_byte(13 + 16, 6);           // icon out of range
    expect_invalid_with_byte(13 + 16, SLATE_ICON_NONE);   // first pick empty but the second is set
    expect_invalid_with_byte(13 + 25 * 2 + 3, '\n');      // control char in a name
}

static void test_decode_rejects_repeated_icons(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[14 + 17] = buf[14 + 16];    // P1 picks the same icon twice
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_dirty_name_padding(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[14] = 'A';
    buf[14 + 5] = 'B';      // bytes after the NUL must be zero
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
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
    RUN_TEST(test_step_auto_off_zero_changes_nothing);
    RUN_TEST(test_timer_quick_choices_are_valid_lengths);
    RUN_TEST(test_brightness_and_timer_keep_their_ends);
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
    return UNITY_END();
}
