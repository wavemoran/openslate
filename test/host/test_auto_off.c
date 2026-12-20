#include "slate_auto_off.h"
#include "unity.h"

#define MIN 60000u

static slate_auto_off_t a;

void setUp(void) { slate_auto_off_init(&a, 1000); }
void tearDown(void) {}

void test_switches_off_after_the_idle_time(void)
{
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 10, false, 1000));   // sees the minutes
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 10, false, 1000 + 10 * MIN - 1));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 10, false, 1000 + 10 * MIN));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 10, false, 1000 + 11 * MIN));
}

void test_activity_restarts_the_idle_time(void)
{
    slate_auto_off_check(&a, true, 1, false, 1000);
    slate_auto_off_note_activity(&a, 1000 + 59000);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 1, false, 1000 + 60000));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 1, false, 1000 + 59000 + MIN));
}

void test_older_activity_is_ignored(void)
{
    slate_auto_off_check(&a, true, 1, false, 1000);
    slate_auto_off_note_activity(&a, 500);
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 1, false, 1000 + MIN));
}

void test_disabled_never_switches_off(void)
{
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, false, 10, false, 1000));
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, false, 10, false, 1000 + 100 * MIN));
}

void test_enabling_does_not_use_old_idle_time(void)
{
    slate_auto_off_check(&a, false, 10, false, 1000);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, false, 10, false, 1000 + 30 * MIN));
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 10, false, 1000 + 30 * MIN + 1000));
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 10, false, 1000 + 30 * MIN + 10 * MIN - 1));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 10, false, 1000 + 30 * MIN + 1000 + 10 * MIN));
}

void test_changing_the_minutes_does_not_use_old_idle_time(void)
{
    slate_auto_off_check(&a, true, 60, false, 1000);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 60, false, 1000 + 20 * MIN));
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 10, false, 1000 + 20 * MIN));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 10, false, 1000 + 30 * MIN));
}

void test_zero_minutes_never_switches_off(void)
{
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 0, false, 1000));
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 0, false, 1000 + 100 * MIN));
}

void test_inhibited_counts_as_activity(void)
{
    slate_auto_off_check(&a, true, 5, false, 1000);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 5, true, 1000 + 90 * MIN));
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 5, false, 1000 + 90 * MIN + 5 * MIN - 1));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 5, false, 1000 + 90 * MIN + 5 * MIN));
}

void test_activity_newer_than_now_is_not_idle(void)
{
    slate_auto_off_check(&a, true, 1, false, 1000);
    slate_auto_off_note_activity(&a, 1000 + 2 * MIN + 5);   // written after `now` was read
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 1, false, 1000 + 2 * MIN));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 1, false, 1000 + 3 * MIN + 5));
}

void test_wraparound(void)
{
    const uint32_t start = 0xFFFFFFFFu - 30000u;
    slate_auto_off_init(&a, start);
    slate_auto_off_check(&a, true, 1, false, start);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 1, false, start + 59999u));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 1, false, start + 60000u));
    slate_auto_off_note_activity(&a, start + 50000u);   // after the wrap
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 1, false, start + 60000u));
}

void test_ninety_minutes(void)
{
    slate_auto_off_check(&a, true, 90, false, 1000);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 90, false, 1000 + 90 * MIN - 1));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 90, false, 1000 + 90 * MIN));
    TEST_ASSERT_EQUAL_UINT32(5400000u, 90u * MIN);
    // Across the wrap of the millisecond counter.
    const uint32_t start = 0xFFFFFFFFu - 45u * MIN;
    slate_auto_off_init(&a, start);
    slate_auto_off_check(&a, true, 90, false, start);
    TEST_ASSERT_FALSE(slate_auto_off_check(&a, true, 90, false, start + 90u * MIN - 1u));
    TEST_ASSERT_TRUE(slate_auto_off_check(&a, true, 90, false, start + 90u * MIN));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_switches_off_after_the_idle_time);
    RUN_TEST(test_activity_restarts_the_idle_time);
    RUN_TEST(test_older_activity_is_ignored);
    RUN_TEST(test_disabled_never_switches_off);
    RUN_TEST(test_enabling_does_not_use_old_idle_time);
    RUN_TEST(test_changing_the_minutes_does_not_use_old_idle_time);
    RUN_TEST(test_zero_minutes_never_switches_off);
    RUN_TEST(test_inhibited_counts_as_activity);
    RUN_TEST(test_activity_newer_than_now_is_not_idle);
    RUN_TEST(test_wraparound);
    RUN_TEST(test_ninety_minutes);
    return UNITY_END();
}
