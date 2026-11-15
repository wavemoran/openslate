#include <string.h>

#include "slate_history.h"
#include "unity.h"

#define COMBINE_MS 1500

static slate_history_t h;

void setUp(void) { slate_history_init(&h, COMBINE_MS); }
void tearDown(void) {}

static void life(uint8_t player, int16_t delta, int16_t total, uint32_t now_ms, uint32_t game_s)
{
    slate_history_record(&h, player, SLATE_HIST_LIFE, SLATE_HISTORY_NO_SOURCE, delta, total, now_ms, game_s);
}

static void test_starts_empty(void)
{
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
    TEST_ASSERT_NULL(slate_history_get(&h, 0));
}

static void test_records_newest_first_with_all_fields(void)
{
    life(0, -3, 17, 1000, 12);
    slate_history_record(&h, 2, SLATE_HIST_COMMANDER, 1, 4, 4, 5000, 40);
    slate_history_record(&h, 1, SLATE_HIST_POISON, 3, 2, 2, 9000, 77);   // source ignored
    TEST_ASSERT_EQUAL_UINT16(3, slate_history_count(&h));
    const slate_history_entry_t *e = slate_history_get(&h, 0);
    TEST_ASSERT_EQUAL_UINT8(1, e->player);
    TEST_ASSERT_EQUAL_UINT8(SLATE_HIST_POISON, e->kind);
    TEST_ASSERT_EQUAL_UINT8(SLATE_HISTORY_NO_SOURCE, e->source);
    TEST_ASSERT_EQUAL_UINT32(77, e->time_s);
    e = slate_history_get(&h, 1);
    TEST_ASSERT_EQUAL_UINT8(SLATE_HIST_COMMANDER, e->kind);
    TEST_ASSERT_EQUAL_UINT8(1, e->source);
    TEST_ASSERT_EQUAL_INT16(4, e->delta);
    e = slate_history_get(&h, 2);
    TEST_ASSERT_EQUAL_INT16(-3, e->delta);
    TEST_ASSERT_EQUAL_INT16(17, e->total);
    TEST_ASSERT_EQUAL_UINT32(12, e->time_s);
    TEST_ASSERT_NULL(slate_history_get(&h, 3));
}

static void test_ignores_zero_delta_and_invalid_arguments(void)
{
    life(0, 0, 20, 0, 0);
    life(4, 1, 20, 0, 0);
    slate_history_record(&h, 0, SLATE_HIST_KIND_COUNT, 0, 1, 1, 0, 0);
    slate_history_record(&h, 0, SLATE_HIST_COMMANDER, 0, 1, 1, 0, 0);    // from yourself
    slate_history_record(&h, 0, SLATE_HIST_COMMANDER, 4, 1, 1, 0, 0);
    slate_history_record(&h, 0, SLATE_HIST_COMMANDER, SLATE_HISTORY_NO_SOURCE, 1, 1, 0, 0);
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
}

static void test_quick_changes_combine_and_keep_the_start_time(void)
{
    life(0, 1, 21, 1000, 10);
    life(0, 1, 22, 1500, 11);
    life(0, 3, 25, 2400, 12);   // window slides with each change
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
    const slate_history_entry_t *e = slate_history_get(&h, 0);
    TEST_ASSERT_EQUAL_INT16(5, e->delta);
    TEST_ASSERT_EQUAL_INT16(25, e->total);
    TEST_ASSERT_EQUAL_UINT32(10, e->time_s);
}

static void test_slow_change_starts_a_new_entry(void)
{
    life(0, 1, 21, 1000, 1);
    life(0, 1, 22, 1000 + COMBINE_MS, 3);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
}

static void test_different_player_kind_or_source_do_not_combine(void)
{
    life(0, 1, 21, 0, 0);
    life(1, 1, 21, 10, 0);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
    slate_history_record(&h, 1, SLATE_HIST_POISON, 0, 1, 1, 20, 0);
    TEST_ASSERT_EQUAL_UINT16(3, slate_history_count(&h));
    slate_history_record(&h, 1, SLATE_HIST_COMMANDER, 0, 1, 1, 30, 0);
    slate_history_record(&h, 1, SLATE_HIST_COMMANDER, 2, 1, 1, 40, 0);
    TEST_ASSERT_EQUAL_UINT16(5, slate_history_count(&h));
    slate_history_record(&h, 1, SLATE_HIST_COMMANDER, 2, 2, 3, 50, 0);
    TEST_ASSERT_EQUAL_UINT16(5, slate_history_count(&h));
    TEST_ASSERT_EQUAL_INT16(3, slate_history_get(&h, 0)->delta);
}

static void test_combining_to_zero_removes_the_entry(void)
{
    life(0, 1, 21, 0, 0);
    life(1, 2, 22, 100, 0);
    life(1, -2, 20, 200, 0);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
    // The older entry can't absorb changes after the removal.
    life(0, 1, 22, 300, 0);
    TEST_ASSERT_EQUAL_UINT16(2, slate_history_count(&h));
    // Cancelling the only entry leaves history empty.
    slate_history_clear(&h);
    life(0, 1, 21, 0, 0);
    life(0, -1, 20, 10, 0);
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
}

static void test_combined_delta_saturates(void)
{
    life(0, 30000, 9999, 0, 0);
    life(0, 30000, 9999, 10, 0);
    TEST_ASSERT_EQUAL_INT16(INT16_MAX, slate_history_get(&h, 0)->delta);
    slate_history_clear(&h);
    life(0, -30000, -999, 0, 0);
    life(0, -30000, -999, 10, 0);
    TEST_ASSERT_EQUAL_INT16(INT16_MIN, slate_history_get(&h, 0)->delta);
}

static void test_ring_drops_the_oldest_when_full(void)
{
    for (int i = 0; i < SLATE_HISTORY_CAPACITY + 5; i++) {
        life(i % 4, 1, (int16_t)i, (uint32_t)i * 10000, (uint32_t)i);
    }
    TEST_ASSERT_EQUAL_UINT16(SLATE_HISTORY_CAPACITY, slate_history_count(&h));
    TEST_ASSERT_EQUAL_INT16(SLATE_HISTORY_CAPACITY + 4, slate_history_get(&h, 0)->total);
    TEST_ASSERT_EQUAL_INT16(5, slate_history_get(&h, SLATE_HISTORY_CAPACITY - 1)->total);
}

static void test_clear_and_init_reset_combining(void)
{
    life(0, 1, 21, 0, 0);
    slate_history_clear(&h);
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&h));
    life(0, 1, 21, 10, 0);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
}

static void test_time_wraparound_in_combining(void)
{
    life(0, 1, 21, 0xFFFFFF00u, 0);
    life(0, 1, 22, 0xFFFFFF00u + 400, 0);
    TEST_ASSERT_EQUAL_UINT16(1, slate_history_count(&h));
}

static void fill_mixed(void)
{
    life(0, -3, 17, 0, 5);
    slate_history_record(&h, 1, SLATE_HIST_POISON, 0, 2, 2, 5000, 6);
    slate_history_record(&h, 2, SLATE_HIST_COMMANDER, 3, 7, 7, 10000, 7);
    life(3, 100, 120, 15000, 4000000);
    life(3, -2000, -999, 30000, 4000001);
}

static void expect_same(const slate_history_entry_t *a, const slate_history_entry_t *b)
{
    TEST_ASSERT_EQUAL_UINT8(a->player, b->player);
    TEST_ASSERT_EQUAL_UINT8(a->kind, b->kind);
    TEST_ASSERT_EQUAL_UINT8(a->source, b->source);
    TEST_ASSERT_EQUAL_INT16(a->delta, b->delta);
    TEST_ASSERT_EQUAL_INT16(a->total, b->total);
    TEST_ASSERT_EQUAL_UINT32(a->time_s, b->time_s);
}

static void test_encode_decode_round_trip(void)
{
    fill_mixed();
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    TEST_ASSERT_EQUAL(4 + 1 + 2 + 5 * 11 + 4, n);
    TEST_ASSERT_EQUAL_MEMORY("OSHS", buf, 4);
    slate_history_t out;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_history_decode(buf, n, &out, 999));
    TEST_ASSERT_EQUAL_UINT16(5, slate_history_count(&out));
    TEST_ASSERT_EQUAL_UINT32(999, out.combine_ms);
    for (uint16_t i = 0; i < 5; i++) {
        expect_same(slate_history_get(&h, i), slate_history_get(&out, i));
    }
    // The next change starts a new entry.
    slate_history_record(&out, 3, SLATE_HIST_LIFE, SLATE_HISTORY_NO_SOURCE, 1, 5, 0, 0);
    TEST_ASSERT_EQUAL_UINT16(6, slate_history_count(&out));
}

static void test_round_trip_full_wrapped_ring(void)
{
    for (int i = 0; i < SLATE_HISTORY_CAPACITY + 37; i++) {
        life(i % 4, 1, (int16_t)(i % 100), (uint32_t)i * 10000, (uint32_t)i);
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
    life(0, 1, 1, 0, 0);
    out = h;
    TEST_ASSERT_EQUAL(SLATE_STATE_OK, slate_history_decode(buf, n, &out, 1));
    TEST_ASSERT_EQUAL_UINT16(0, slate_history_count(&out));
}

static void test_encode_rejects_small_buffer(void)
{
    fill_mixed();
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    TEST_ASSERT_EQUAL(0, slate_history_encode(&h, buf, 4 + 1 + 2 + 5 * 11 + 3));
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

static void expect_invalid_after(size_t offset, uint8_t value)
{
    life(0, -3, 17, 0, 5);
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    buf[7 + offset] = value;
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_invalid_entries_with_valid_crc(void)
{
    expect_invalid_after(0, 4);      // player
    expect_invalid_after(1, 3);      // kind
    expect_invalid_after(2, 1);      // source on a life entry
    // delta 0
    life(0, -3, 17, 0, 5);
    uint8_t zero[SLATE_HISTORY_ENCODED_MAX];
    size_t zn = slate_history_encode(&h, zero, sizeof(zero));
    zero[7 + 3] = 0;
    zero[7 + 4] = 0;
    reseal(zero, zn);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(zero, zn));
    // life total out of range: 0x7FFF
    life(0, -3, 17, 0, 5);
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    buf[7 + 5] = 0xFF;
    buf[7 + 6] = 0x7F;
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_bad_totals_per_kind_and_commander_source(void)
{
    slate_history_record(&h, 1, SLATE_HIST_POISON, 0, 2, 2, 0, 0);
    uint8_t buf[SLATE_HISTORY_ENCODED_MAX];
    size_t n = slate_history_encode(&h, buf, sizeof(buf));
    buf[7 + 5] = 100;   // poison 100 > 99
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));

    slate_history_clear(&h);
    slate_history_record(&h, 1, SLATE_HIST_COMMANDER, 0, 2, 2, 0, 0);
    n = slate_history_encode(&h, buf, sizeof(buf));
    buf[7 + 2] = SLATE_HISTORY_NO_SOURCE;    // commander entry needs a source
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
    buf[7 + 2] = 0;
    buf[7 + 5] = 100;
    reseal(buf, n);
    TEST_ASSERT_EQUAL(SLATE_STATE_ERR_INVALID, decode(buf, n));
}

static void test_decode_rejects_count_above_capacity(void)
{
    uint8_t buf[7 + 201 * 11 + 4];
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
    RUN_TEST(test_starts_empty);
    RUN_TEST(test_records_newest_first_with_all_fields);
    RUN_TEST(test_ignores_zero_delta_and_invalid_arguments);
    RUN_TEST(test_quick_changes_combine_and_keep_the_start_time);
    RUN_TEST(test_slow_change_starts_a_new_entry);
    RUN_TEST(test_different_player_kind_or_source_do_not_combine);
    RUN_TEST(test_combining_to_zero_removes_the_entry);
    RUN_TEST(test_combined_delta_saturates);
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
    RUN_TEST(test_decode_rejects_bad_totals_per_kind_and_commander_source);
    RUN_TEST(test_decode_rejects_count_above_capacity);
    return UNITY_END();
}
