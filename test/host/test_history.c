#include <string.h>

#include "slate_history.h"
#include "unity.h"

#define COMBINE_MS 1500

static slate_history_t h;

void setUp(void) { slate_history_init(&h, COMBINE_MS); }
void tearDown(void) {}

static void rec(uint8_t player, int16_t delta, int16_t total, uint32_t now_ms, uint32_t game_s)
{
    slate_history_record(&h, player, delta, total, now_ms, game_s);
}

static void test_capacity_is_200(void)
{
    TEST_ASSERT_EQUAL(200, SLATE_HISTORY_CAPACITY);
}

static void test_starts_empty(void)
{
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
    TEST_ASSERT_NULL(slate_history_get(&h, 0));
}

static void test_records_newest_first_with_all_fields(void)
{
    rec(0, -3, 7, 1000, 12);
    rec(2, 4, 4, 5000, 40);
    rec(1, 2, 2, 9000, 77);
    TEST_ASSERT_EQUAL_UINT16(3, slate_history_count(&h));
    const slate_history_entry_t *e = slate_history_get(&h, 0);
    TEST_ASSERT_EQUAL_UINT8(1, e->player);
    TEST_ASSERT_EQUAL_UINT32(77, e->time_s);
    e = slate_history_get(&h, 1);
    TEST_ASSERT_EQUAL_UINT8(2, e->player);
    TEST_ASSERT_EQUAL_INT16(4, e->delta);
    e = slate_history_get(&h, 2);
    TEST_ASSERT_EQUAL_INT16(-3, e->delta);
    TEST_ASSERT_EQUAL_INT16(7, e->total);
    TEST_ASSERT_EQUAL_UINT32(12, e->time_s);
    TEST_ASSERT_NULL(slate_history_get(&h, 3));
}

static void test_ignores_zero_delta_and_invalid_arguments(void)
{
    rec(0, 0, 20, 0, 0);
    rec(4, 1, 20, 0, 0);        // player out of range
    rec(0, 100, 99, 0, 0);      // delta out of range
    rec(0, -100, 0, 0, 0);
    rec(0, 1, 100, 0, 0);       // total out of range
    rec(0, -1, -1, 0, 0);
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
    rec(0, 99, 99, 0, 0);       // the extremes are fine
    rec(1, -99, 0, 0, 0);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
}

static void test_quick_changes_combine_and_keep_the_start_time(void)
{
    rec(0, 1, 21, 0, 10);
    rec(0, 1, 22, 1000, 11);
    rec(0, 1, 23, 1500, 11);    // window slides with each change
    rec(0, 3, 26, 2400, 12);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
    const slate_history_entry_t *e = slate_history_get(&h, 0);
    TEST_ASSERT_EQUAL_INT16(6, e->delta);
    TEST_ASSERT_EQUAL_INT16(26, e->total);
    TEST_ASSERT_EQUAL_UINT32(10, e->time_s);
}

static void test_slow_change_starts_a_new_entry(void)
{
    rec(0, 1, 21, 1000, 1);
    rec(0, 1, 22, 1000 + COMBINE_MS, 3);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
}

static void test_different_player_does_not_combine(void)
{
    rec(0, 1, 21, 0, 0);
    rec(1, 1, 21, 10, 0);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
    rec(1, 2, 23, 20, 0);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
    TEST_ASSERT_EQUAL_INT16(3, slate_history_get(&h, 0)->delta);
}

static void test_combining_to_zero_removes_the_entry(void)
{
    rec(0, 1, 21, 0, 0);
    rec(1, 2, 22, 100, 0);
    rec(1, -2, 20, 200, 0);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
    // The older entry can't absorb changes after the removal.
    rec(0, 1, 22, 300, 0);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
    // Cancelling the only entry leaves history empty.
    slate_history_clear(&h);
    rec(0, 1, 21, 0, 0);
    rec(0, -1, 20, 10, 0);
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
}

static void test_combined_delta_saturates_at_99(void)
{
    rec(0, 60, 60, 0, 0);
    rec(0, 60, 99, 10, 0);
    TEST_ASSERT_EQUAL_INT16(99, slate_history_get(&h, 0)->delta);
    slate_history_clear(&h);
    rec(0, -60, 0, 0, 0);
    rec(0, -60, 0, 10, 0);
    TEST_ASSERT_EQUAL_INT16(-99, slate_history_get(&h, 0)->delta);
}

static void test_ring_drops_the_oldest_when_full(void)
{
    for (int i = 0; i < SLATE_HISTORY_CAPACITY + 5; i++) {
        rec((uint8_t)(i % 4), 1, (int16_t)(i % 100), (uint32_t)i * 10000, (uint32_t)i);
    }
    TEST_ASSERT_EQUAL_UINT16(SLATE_HISTORY_CAPACITY, slate_history_count(&h));
    TEST_ASSERT_EQUAL_UINT32(SLATE_HISTORY_CAPACITY + 4, slate_history_get(&h, 0)->time_s);
    TEST_ASSERT_EQUAL_UINT32(5, slate_history_get(&h, SLATE_HISTORY_CAPACITY - 1)->time_s);
}

static void test_clear_and_init_reset_combining(void)
{
    rec(0, 1, 21, 0, 0);
    slate_history_clear(&h);
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
    rec(0, 1, 21, 10, 0);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
}

static void test_time_wraparound_in_combining(void)
{
    rec(0, 1, 21, 0xFFFFFF00u, 0);
    rec(0, 1, 22, 0xFFFFFF00u + 400, 0);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
}

static void fill_mixed(void)
{
    rec(0, -3, 17, 0, 5);
    rec(1, 2, 2, 5000, 6);
    rec(2, 7, 7, 10000, 7);
    rec(3, 99, 99, 15000, 4000000);
    rec(3, -98, 1, 30000, 4000001);
}

static void expect_same(const slate_history_entry_t *a, const slate_history_entry_t *b)
{
    TEST_ASSERT_EQUAL_UINT8(a->player, b->player);
    TEST_ASSERT_EQUAL_INT16(a->delta, b->delta);
    TEST_ASSERT_EQUAL_INT16(a->total, b->total);
    TEST_ASSERT_EQUAL_UINT32(a->time_s, b->time_s);
}

static void test_encode_decode_round_trip(void)
{
    fill_mixed();
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(4 + 1 + 2 + 5 * 9 + 4, n);
    TEST_ASSERT_EQUAL_MEMORY("OSHS", buf, 4);
    slate_history_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_history_decode(buf, n, &out, 999));
    TEST_ASSERT_EQUAL_UINT16(5, slate_history_count(&out));
    TEST_ASSERT_EQUAL_UINT32(999, out.combine_ms);
    for (uint16_t i = 0; i < 5; i++) {
        expect_same(slate_history_get(&h, i), slate_history_get(&out, i));
    }
    // The next change starts a new entry.
    slate_history_record(&out, 3, 1, 5, 0, 0);
    TEST_ASSERT_EQUAL_UINT16(6, slate_history_count(&out));
}

static void test_round_trip_full_wrapped_ring(void)
{
    for (int i = 0; i < SLATE_HISTORY_CAPACITY + 37; i++) {
        rec((uint8_t)(i % 4), 1, (int16_t)(i % 100), (uint32_t)i * 10000, (uint32_t)i);
    }
    static uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_HISTORY_ENCODED_MAX, n);
    slate_history_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_history_decode(buf, n, &out, COMBINE_MS));
    for (uint16_t i = 0; i < SLATE_HISTORY_CAPACITY; i++) {
        expect_same(slate_history_get(&h, i), slate_history_get(&out, i));
    }
}

static void test_empty_round_trip(void)
{
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(11, n);
    slate_history_t out;
    rec(0, 1, 1, 0, 0);
    out = h;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_history_decode(buf, n, &out, 1));
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&out));
}

static void test_encode_rejects_small_buffer(void)
{
    fill_mixed();
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    TEST_ASSERT_EQUAL(0, slate_history_encode(&h, buf, 4 + 1 + 2 + 5 * 9 + 3));
}

static slate_state_result_t decode(const uint8_t *buf, size_t len)
{
    slate_history_t out;
    memset(&out, 0x5A, sizeof(out));
    slate_history_t before = out;
    slate_state_result_t r = slate_history_decode(buf, len, &out, 1);
    if (r != SLATE_STATE_OK) {
        TEST_ASSERT_EQUAL_MEMORY(&before, &out, sizeof(out));
    }
    return r;
}

static void test_decode_rejects_truncated_and_oversized(void)
{
    fill_mixed();
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX + 1];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    for (size_t len = 0; len < n; len++) {
        TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(buf, len));
    }
    buf[n] = 0;
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_SIZE, decode(buf, n + 1));
}

static void test_decode_rejects_bad_magic_version_and_crc(void)
{
    fill_mixed();
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    uint8_t copy[SLATE_HISTORY_ENCODED_MAX];
    memcpy(copy, buf, n);
    copy[1] = 'X';
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_MAGIC, decode(copy, n));
    memcpy(copy, buf, n);
    copy[4] = 2;
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_VERSION, decode(copy, n));
    for (size_t i = 5; i < n; i++) {
        memcpy(copy, buf, n);
        copy[i] ^= 0x10;
        slate_state_result_t r = decode(copy, n);
        TEST_ASSERT_TRUE(r == SLATE_STATE_ERR_CRC || r == SLATE_STATE_ERR_SIZE);
    }
}

// Re-seal a modified blob with a valid CRC.
static void reseal(uint8_t *buf, size_t n)
{
    uint32_t crc = slate_crc32(buf, n - 4);
    for (int i = 0; i < 4; i++) {
        buf[n - 4 + (size_t)i] = (uint8_t)(crc >> (8 * i));
    }
}

// Entry layout after the 7-byte header: player, delta (2), total (2), time (4).
static void expect_invalid_with(size_t offset, uint8_t lo, uint8_t hi, size_t bytes)
{
    slate_history_clear(&h);
    rec(0, -3, 17, 0, 5);
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    buf[7 + offset] = lo;
    if (bytes == 2) {
        buf[7 + offset + 1] = hi;
    }
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_invalid_entries_with_valid_crc(void)
{
    expect_invalid_with(0, 4, 0, 1);        // player 4
    expect_invalid_with(1, 0, 0, 2);        // delta 0
    expect_invalid_with(1, 100, 0, 2);      // delta 100
    expect_invalid_with(1, 0x9C, 0xFF, 2);  // delta -100
    expect_invalid_with(3, 100, 0, 2);      // total 100
    expect_invalid_with(3, 0xFF, 0xFF, 2);  // total -1
}

static void test_decode_rejects_count_above_capacity(void)
{
    uint8_t buf[7 + 201 * 9 + 4];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, "OSHS", 4);
    buf[4] = 1;
    buf[5] = 201;
    reseal(buf, sizeof(buf));
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, sizeof(buf)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_capacity_is_200);
    RUN_TEST(test_starts_empty);
    RUN_TEST(test_records_newest_first_with_all_fields);
    RUN_TEST(test_ignores_zero_delta_and_invalid_arguments);
    RUN_TEST(test_quick_changes_combine_and_keep_the_start_time);
    RUN_TEST(test_slow_change_starts_a_new_entry);
    RUN_TEST(test_different_player_does_not_combine);
    RUN_TEST(test_combining_to_zero_removes_the_entry);
    RUN_TEST(test_combined_delta_saturates_at_99);
    RUN_TEST(test_ring_drops_the_oldest_when_full);
    RUN_TEST(test_clear_and_init_reset_combining);
    RUN_TEST(test_time_wraparound_in_combining);
    RUN_TEST(test_encode_decode_round_trip);
    RUN_TEST(test_round_trip_full_wrapped_ring);
    RUN_TEST(test_empty_round_trip);
    RUN_TEST(test_encode_rejects_small_buffer);
    RUN_TEST(test_decode_rejects_truncated_and_oversized);
    RUN_TEST(test_decode_rejects_bad_magic_version_and_crc);
    RUN_TEST(test_decode_rejects_invalid_entries_with_valid_crc);
    RUN_TEST(test_decode_rejects_count_above_capacity);
    return UNITY_END();
}
