#include <string.h>

#include "slate_state_codec.h"
#include "unity.h"

static slate_game_t game;
static uint8_t buf[SLATE_STATE_SIZE];

void setUp(void)
{
    slate_game_new(&game, 4);
    slate_game_adjust(&game, 0, 3);
    slate_game_adjust(&game, 2, 41);
    slate_game_adjust(&game, 3, 99);
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&game, buf, sizeof(buf)));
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
    TEST_ASSERT_EQUAL_UINT8(2, buf[4]);
    TEST_ASSERT_EQUAL_UINT8(4, buf[5]);
    TEST_ASSERT_EQUAL_UINT8(3, buf[6]);
    TEST_ASSERT_EQUAL_UINT8(0, buf[7]);
    TEST_ASSERT_EQUAL_UINT8(41, buf[8]);
    TEST_ASSERT_EQUAL_UINT8(99, buf[9]);
}

static void test_round_trip(void)
{
    slate_game_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_state_decode(buf, sizeof(buf), &out));
    TEST_ASSERT_EQUAL_MEMORY(&game, &out, sizeof(game));
}

static void test_round_trip_every_player_count(void)
{
    for (uint8_t n = 1; n <= SLATE_MAX_PLAYERS; n++) {
        slate_game_new(&game, n);
        slate_game_adjust(&game, (uint8_t)(n - 1), 17);
        TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&game, buf, sizeof(buf)));
        slate_game_t out;
        TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_state_decode(buf, sizeof(buf), &out));
        TEST_ASSERT_EQUAL_MEMORY(&game, &out, sizeof(game));
    }
}

static void test_encode_rejects_small_buffer(void)
{
    uint8_t small[SLATE_STATE_SIZE - 1];
    TEST_ASSERT_EQUAL(0, slate_state_encode(&game, small, sizeof(small)));
}

static void expect_rejected(const uint8_t *data, size_t len, slate_state_result_t expected)
{
    slate_game_t out;
    memset(&out, 0xAB, sizeof(out));
    slate_game_t untouched = out;
    TEST_ASSERT_EQUAL(expected, slate_state_decode(data, len, &out));
    TEST_ASSERT_EQUAL_MEMORY(&untouched, &out, sizeof(out));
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

static void test_rejects_version_1_blobs(void)
{
    buf[4] = 1;   // saved before the 2026-11-30 seat order and default names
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
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&bad, buf, sizeof(buf)));
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_INVALID);

    bad = game;
    bad.damage[0] = SLATE_DAMAGE_MAX + 1;
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&bad, buf, sizeof(buf)));
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_INVALID);

    slate_game_new(&bad, 2);
    bad.damage[3] = 1;      // a seat that is not in the game
    TEST_ASSERT_EQUAL(SLATE_STATE_SIZE, slate_state_encode(&bad, buf, sizeof(buf)));
    expect_rejected(buf, sizeof(buf), SLATE_STATE_ERR_INVALID);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc32_matches_standard_check_value);
    RUN_TEST(test_encoded_layout);
    RUN_TEST(test_round_trip);
    RUN_TEST(test_round_trip_every_player_count);
    RUN_TEST(test_encode_rejects_small_buffer);
    RUN_TEST(test_rejects_wrong_size);
    RUN_TEST(test_rejects_bad_magic);
    RUN_TEST(test_rejects_unknown_version);
    RUN_TEST(test_rejects_version_1_blobs);
    RUN_TEST(test_rejects_every_single_bit_flip_after_the_version);
    RUN_TEST(test_rejects_truncation_at_every_length);
    RUN_TEST(test_rejects_valid_crc_with_invalid_contents);
    return UNITY_END();
}
