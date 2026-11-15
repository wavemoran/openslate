#include <string.h>

#include "slate_settings.h"
#include "unity.h"

static slate_settings_t s;

void setUp(void) { slate_settings_defaults(&s); }
void tearDown(void) {}

static void test_defaults_are_valid(void)
{
    TEST_ASSERT_TRUE(slate_settings_is_valid(&s));
    TEST_ASSERT_TRUE(s.auto_off_enabled);
    TEST_ASSERT_EQUAL_UINT8(10, s.auto_off_minutes);
    TEST_ASSERT_EQUAL_UINT8(55, s.timer_minutes);
    TEST_ASSERT_TRUE(s.timer_enabled);
    TEST_ASSERT_EQUAL_UINT8(SLATE_BATTERY_DISPLAY_ICON, s.battery_display);
    TEST_ASSERT_EQUAL_UINT8(60, s.brightness);
    TEST_ASSERT_EQUAL_UINT8(SLATE_LAYOUT_3P_TOP_SINGLE, s.layout_3p);
    TEST_ASSERT_EQUAL_UINT8(1, s.repeat_step);
}

static void test_preset_defaults_per_player_count(void)
{
    const int16_t life[4] = { 20, 20, 40, 40 };
    for (uint8_t n = 1; n <= 4; n++) {
        const slate_preset_t *p = slate_settings_preset(&s, n);
        TEST_ASSERT_NOT_NULL(p);
        TEST_ASSERT_EQUAL_INT16(life[n - 1], p->starting_life);
        TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_UP_DOWN, p->counting_mode);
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
    s.presets[1].starting_life = 30;
    s.presets[1].counting_mode = SLATE_COUNT_LEFT_RIGHT;
    strcpy(s.presets[1].players[0].name, "Ann");
    s.presets[3].starting_life = 25;
    TEST_ASSERT_TRUE(slate_settings_reset_preset(&s, 2));
    TEST_ASSERT_EQUAL_INT16(20, s.presets[1].starting_life);
    TEST_ASSERT_EQUAL_UINT8(SLATE_COUNT_UP_DOWN, s.presets[1].counting_mode);
    TEST_ASSERT_EQUAL_STRING("", s.presets[1].players[0].name);
    TEST_ASSERT_EQUAL_INT16(25, s.presets[3].starting_life);
}

static void test_validity_checks(void)
{
    slate_settings_t bad;
    bad = s; bad.auto_off_minutes = 7;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.timer_minutes = 4;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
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
    bad = s; bad.layout_3p = SLATE_LAYOUT_3P_COUNT;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.repeat_step = 2;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.repeat_step = 5;
    TEST_ASSERT_TRUE(slate_settings_is_valid(&bad));
    bad = s; bad.presets[2].starting_life = 0;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.presets[2].starting_life = 1000;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; bad.presets[0].counting_mode = SLATE_COUNT_MODE_COUNT;
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
    bad = s; strcpy(bad.presets[3].players[3].name, " x");
    TEST_ASSERT_FALSE(slate_settings_is_valid(&bad));
}

static void test_step_auto_off(void)
{
    TEST_ASSERT_EQUAL_UINT8(15, slate_settings_step_auto_off(10, 1));
    TEST_ASSERT_EQUAL_UINT8(5, slate_settings_step_auto_off(10, -1));
    TEST_ASSERT_EQUAL_UINT8(60, slate_settings_step_auto_off(60, 1));
    TEST_ASSERT_EQUAL_UINT8(1, slate_settings_step_auto_off(1, -1));
    TEST_ASSERT_EQUAL_UINT8(15, slate_settings_step_auto_off(12, 1));
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_auto_off(12, -1));
    TEST_ASSERT_EQUAL_UINT8(60, slate_settings_step_auto_off(200, 1));
    TEST_ASSERT_EQUAL_UINT8(1, slate_settings_step_auto_off(0, -1));
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_auto_off(11, 0));
    TEST_ASSERT_EQUAL_UINT8(15, slate_settings_step_auto_off(14, 0));
    TEST_ASSERT_EQUAL_UINT8(1, slate_settings_step_auto_off(0, 0));
    TEST_ASSERT_EQUAL_UINT8(5, slate_settings_step_auto_off(5, 0));
    TEST_ASSERT_EQUAL_UINT8(2, slate_settings_step_auto_off(3, 0));   // tie keeps the smaller
}

static void test_step_timer_brightness_and_life(void)
{
    TEST_ASSERT_EQUAL_UINT8(60, slate_settings_step_timer(55, 1));
    TEST_ASSERT_EQUAL_UINT8(50, slate_settings_step_timer(55, -1));
    TEST_ASSERT_EQUAL_UINT8(55, slate_settings_step_timer(55, 0));
    TEST_ASSERT_EQUAL_UINT8(5, slate_settings_step_timer(5, -1));
    TEST_ASSERT_EQUAL_UINT8(180, slate_settings_step_timer(180, 1));
    TEST_ASSERT_EQUAL_UINT8(70, slate_settings_step_brightness(60, 1));
    TEST_ASSERT_EQUAL_UINT8(50, slate_settings_step_brightness(60, -1));
    TEST_ASSERT_EQUAL_UINT8(60, slate_settings_step_brightness(60, 0));
    TEST_ASSERT_EQUAL_UINT8(10, slate_settings_step_brightness(10, -1));
    TEST_ASSERT_EQUAL_UINT8(100, slate_settings_step_brightness(100, 1));
    TEST_ASSERT_EQUAL_INT16(21, slate_settings_step_starting_life(20, 1));
    TEST_ASSERT_EQUAL_INT16(19, slate_settings_step_starting_life(20, -1));
    TEST_ASSERT_EQUAL_INT16(20, slate_settings_step_starting_life(20, 0));
    TEST_ASSERT_EQUAL_INT16(1, slate_settings_step_starting_life(1, -1));
    TEST_ASSERT_EQUAL_INT16(999, slate_settings_step_starting_life(999, 1));
}

static void customize(void)
{
    s.auto_off_enabled = false;
    s.auto_off_minutes = 30;
    s.timer_minutes = 90;
    s.timer_enabled = false;
    s.battery_display = SLATE_BATTERY_DISPLAY_ICON_PERCENT;
    s.brightness = 100;
    s.layout_3p = SLATE_LAYOUT_3P_BOTTOM_SINGLE;
    s.repeat_step = 5;
    s.presets[0].starting_life = 999;
    s.presets[2].starting_life = 1;
    s.presets[3].counting_mode = SLATE_COUNT_LEFT_RIGHT;
    strcpy(s.presets[3].players[2].name, "Twelve chars!");   // truncated below
    s.presets[3].players[2].name[SLATE_NAME_MAX] = '\0';
    s.presets[3].players[2].icon = SLATE_ICON_NONE;
    s.presets[3].players[2].color = 0x123456;
    strcpy(s.presets[1].players[1].name, "Ann");
}

static void test_encode_decode_round_trip(void)
{
    customize();
    TEST_ASSERT_TRUE(slate_settings_is_valid(&s));
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(285, n);
    TEST_ASSERT_EQUAL_MEMORY("OSST", buf, 4);
    slate_settings_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &out));
    TEST_ASSERT_EQUAL_MEMORY(&s, &out, sizeof(s));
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
    TEST_ASSERT_EQUAL(0, slate_settings_encode(&s, buf, 284));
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

static void test_decode_rejects_bad_magic_and_wrong_versions(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    uint8_t copy[SLATE_SETTINGS_ENCODED_MAX];
    memcpy(copy, buf, n);
    copy[0] = 'X';
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_MAGIC, decode(copy, n));
    for (int v = 0; v < 256; v++) {
        if (v == 1) {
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
    expect_invalid_with_byte(5, 2);     // auto_off_enabled
    expect_invalid_with_byte(6, 7);     // auto_off_minutes
    expect_invalid_with_byte(7, 4);     // timer_minutes
    expect_invalid_with_byte(8, 2);     // timer_enabled
    expect_invalid_with_byte(9, 3);     // battery_display
    expect_invalid_with_byte(10, 0);    // brightness
    expect_invalid_with_byte(11, 2);    // layout_3p
    expect_invalid_with_byte(12, 3);    // repeat_step
    expect_invalid_with_byte(13 + 2, 2);          // counting mode of preset 0
    expect_invalid_with_byte(13 + 3, ' ');        // leading space in a name
    expect_invalid_with_byte(13 + 3 + 12, 6);     // icon out of range
    expect_invalid_with_byte(13 + 3 + 16 * 3 + 3, '\n');   // control char in a name
}

static void test_decode_rejects_dirty_name_padding(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[13 + 3] = 'A';
    buf[13 + 3 + 5] = 'B';      // bytes after the NUL must be zero
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_bad_starting_life(void)
{
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    buf[13] = 0;
    buf[14] = 0;
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_full_length_name_round_trips(void)
{
    memcpy(s.presets[0].players[0].name, "abcdefghijkl", 12);
    uint8_t buf[SLATE_SETTINGS_ENCODED_MAX];
    size_t n = slate_settings_encode(&s, buf, sizeof(buf));
    slate_settings_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_settings_decode(buf, n, &out));
    TEST_ASSERT_EQUAL_STRING("abcdefghijkl", out.presets[0].players[0].name);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_defaults_are_valid);
    RUN_TEST(test_preset_defaults_per_player_count);
    RUN_TEST(test_preset_lookup_rejects_bad_counts);
    RUN_TEST(test_reset_preset_restores_only_that_mode);
    RUN_TEST(test_validity_checks);
    RUN_TEST(test_step_auto_off);
    RUN_TEST(test_step_timer_brightness_and_life);
    RUN_TEST(test_encode_decode_round_trip);
    RUN_TEST(test_defaults_round_trip);
    RUN_TEST(test_encode_rejects_small_buffer);
    RUN_TEST(test_decode_rejects_truncated_input_at_every_length);
    RUN_TEST(test_decode_rejects_bad_magic_and_wrong_versions);
    RUN_TEST(test_decode_rejects_every_single_bit_flip);
    RUN_TEST(test_decode_rejects_invalid_fields_with_a_valid_crc);
    RUN_TEST(test_decode_rejects_dirty_name_padding);
    RUN_TEST(test_decode_rejects_bad_starting_life);
    RUN_TEST(test_full_length_name_round_trips);
    return UNITY_END();
}
