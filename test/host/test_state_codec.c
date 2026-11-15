#include <string.h>

#include "slate_state_codec.h"
#include "unity.h"

static slate_game_t game;
static uint8_t buf[SLATE_STATE_SIZE];

void setUp(void)
{
    slate_game_new(&game, 4, 40);
    slate_game_adjust(&game, 0, -3);
    slate_game_adjust_poison(&game, 1, 2);
    slate_game_adjust_commander(&game, 2, 3, 7);
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&game, 3, buf, sizeof(buf)));
}

void tearDown(void) {}

static void test_crc32_matches_standard_check_value(void)
{
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926, slate_crc32((const uint8_t *)"123456789", 9));
    TEST_ASSERT_EQUAL_HEX32(0x00000000, slate_crc32(NULL, 0));
}

static void test_encoded_layout(void)
{
    TEST_ASSERT_EQUAL_MEMORY("OSCK", buf, 4);
    TEST_ASSERT_EQUAL_UINT8(1, buf[4]);
    TEST_ASSERT_EQUAL_UINT8(4, buf[5]);
    TEST_ASSERT_EQUAL_UINT8(3, buf[6]);
    TEST_ASSERT_EQUAL_UINT8(40, buf[7]);
    TEST_ASSERT_EQUAL_UINT8(37, buf[9]);          // life[0]
    TEST_ASSERT_EQUAL_UINT8(2, buf[17 + 1]);      // poison[1]
    TEST_ASSERT_EQUAL_UINT8(7, buf[21 + 2 * 4 + 3]);  // cmd[2][3]
}

static void test_round_trip(void)
{
    slate_game_t out;
    uint8_t preset = 99;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_state_decode(buf, sizeof(buf), &out, &preset));
    TEST_ASSERT_EQUAL_MEMORY(&game, &out, sizeof(game));
    TEST_ASSERT_EQUAL_UINT8(3, preset);
}

static void test_round_trip_extremes(void)
{
    slate_game_new(&game, 2, SLATE_STARTING_LIFE_MAX);
    slate_game_adjust(&game, 0, -32000);
    slate_game_adjust(&game, 1, 32000);
    slate_game_adjust_poison(&game, 0, 200);
    slate_game_adjust_commander(&game, 0, 1, 200);
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&game, 1, buf, sizeof(buf)));
    slate_game_t out;
    uint8_t preset;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_state_decode(buf, sizeof(buf), &out, &preset));
    TEST_ASSERT_EQUAL_MEMORY(&game, &out, sizeof(game));
}

static void test_encode_rejects_small_buffer(void)
{
    uint8_t small[SLATE_STATE_SIZE - 1];
    TEST_ASSERT_EQUAL(0, slate_state_encode(&game, 0, small, sizeof(small)));
}

static void expect_rejected(const uint8_t *data, size_t len, slate_state_result_t expected)
{
    slate_game_t out;
    memset(&out, 0xAB, sizeof(out));
    slate_game_t untouched = out;
    uint8_t preset = 77;
    TEST_ASSERT_EQUAL(expected, slate_state_decode(data, len, &out, &preset));
    TEST_ASSERT_EQUAL_MEMORY(&untouched, &out, sizeof(out));
    TEST_ASSERT_EQUAL_UINT8(77, preset);
}

static void test_rejects_wrong_size(void)
{
    expect_rejected(buf, SLATE_STATE_SIZE - 1, SLATE_STATE_ERR_SIZE);
    expect_rejected(buf, 0, SLATE_STATE_ERR_SIZE);
    uint8_t big[SLATE_STATE_SIZE + 1];
    memcpy(big, buf, sizeof(buf));
    big[SLATE_STATE_SIZE] = 0;
    expect_rejected(big, sizeof(big), SLATE_STATE_ERR_SIZE);
}

static void test_rejects_bad_magic(void)
{
    buf[0] = 'X';
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_MAGIC);
}

static void test_rejects_unknown_version(void)
{
    buf[4] = SLATE_STATE_VERSION + 1;
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_VERSION);
}

static void test_rejects_every_single_bit_flip_after_the_version(void)
{
    for (size_t i = 5; i < SLATE_STATE_SIZE; i++) {
        for (int bit = 0; bit < 8; bit++) {
            uint8_t copy[SLATE_STATE_SIZE];
            memcpy(copy, buf, sizeof(copy));
            copy[i] ^= (uint8_t)(1u << bit);
            expect_rejected(copy, sizeof(copy), SLATE_STATE_ERR_CRC);
        }
    }
}

static void test_rejects_truncation_at_every_length(void)
{
    for (size_t len = 0; len < SLATE_STATE_SIZE; len++) {
        expect_rejected(buf, len, SLATE_STATE_ERR_SIZE);
    }
}

static void test_rejects_valid_crc_with_invalid_contents(void)
{
    slate_game_t bad = game;
    bad.player_count = 0;
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&bad, 0, buf, sizeof(buf)));
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_INVALID);

    bad = game;
    bad.life[0] = SLATE_LIFE_MAX + 1;
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&bad, 0, buf, sizeof(buf)));
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_INVALID);

    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&game, SLATE_MAX_PLAYERS, buf, sizeof(buf)));
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_INVALID);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc32_matches_standard_check_value);
    RUN_TEST(test_encoded_layout);
    RUN_TEST(test_round_trip);
    RUN_TEST(test_round_trip_extremes);
    RUN_TEST(test_encode_rejects_small_buffer);
    RUN_TEST(test_rejects_wrong_size);
    RUN_TEST(test_rejects_bad_magic);
    RUN_TEST(test_rejects_unknown_version);
    RUN_TEST(test_rejects_every_single_bit_flip_after_the_version);
    RUN_TEST(test_rejects_truncation_at_every_length);
    RUN_TEST(test_rejects_valid_crc_with_invalid_contents);
    return UNITY_END();
}
