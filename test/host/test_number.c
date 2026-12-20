#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "slate_number.h"
#include "unity.h"

void setUp(void) {}

void tearDown(void) {}

static void test_every_value_0_to_99(void)
{
    const int32_t ambiguous[] = { 6, 9, 66, 68, 86, 89, 98, 99 };
    for (int32_t v = 0; v <= 99; v++) {
        bool expected = false;
        for (size_t i = 0; i < sizeof(ambiguous) / sizeof(ambiguous[0]); i++) {
            expected = expected || ambiguous[i] == v;
        }
        TEST_ASSERT_EQUAL_MESSAGE(expected, slate_number_rotation_ambiguous(v), "value");
    }
}

static void test_self_symmetric_values_are_not_ambiguous(void)
{
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(0));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(8));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(88));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(69));   // rotates to itself
}

static void test_leading_zero_after_rotation_is_not_ambiguous(void)
{
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(60));   // "09"
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(90));   // "06"
}

static void test_negative_values(void)
{
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(-1));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(-6));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(INT32_MIN));
}

static void test_larger_values(void)
{
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(609));  // rotates to itself
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(106));  // 1 can't rotate
    TEST_ASSERT_TRUE(slate_number_rotation_ambiguous(669));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(986));  // rotates to itself
    TEST_ASSERT_TRUE(slate_number_rotation_ambiguous(966));
    TEST_ASSERT_FALSE(slate_number_rotation_ambiguous(2147483647));  // contains 2
}

static void test_underline_metrics_and_width(void)
{
    int16_t thick, gap;
    slate_underline_metrics(236, &thick, &gap);
    TEST_ASSERT_EQUAL_INT16(7, thick);
    TEST_ASSERT_EQUAL_INT16(4, gap);
    slate_underline_metrics(200, &thick, &gap);
    TEST_ASSERT_EQUAL_INT16(6, thick);
    TEST_ASSERT_EQUAL_INT16(5, gap);
    slate_underline_metrics(88, &thick, &gap);
    TEST_ASSERT_EQUAL_INT16(4, thick);
    TEST_ASSERT_EQUAL_INT16(4, gap);
    TEST_ASSERT_EQUAL_INT16(70, slate_underline_width(100));
    TEST_ASSERT_EQUAL_INT16(0, slate_underline_width(0));
}

static void test_underline_placement_squeezes_the_gap_then_the_thickness(void)
{
    int16_t top, thick;
    // Room to spare: the wanted gap and thickness.
    TEST_ASSERT_TRUE(slate_underline_place(100, 120, 6, 5, &top, &thick));
    TEST_ASSERT_EQUAL_INT16(105, top);
    TEST_ASSERT_EQUAL_INT16(6, thick);
    TEST_ASSERT_TRUE(slate_underline_place(100, 111, 6, 5, &top, &thick));    // exactly
    TEST_ASSERT_EQUAL_INT16(105, top);
    // One row short: the gap gives (6 + 4 = 10 fits 110).
    TEST_ASSERT_TRUE(slate_underline_place(100, 110, 6, 5, &top, &thick));
    TEST_ASSERT_EQUAL_INT16(104, top);
    TEST_ASSERT_EQUAL_INT16(6, thick);
    // The gap is down to 3 and still short: the thickness gives (3 + 5 = 8 fits 108).
    TEST_ASSERT_TRUE(slate_underline_place(100, 108, 7, 4, &top, &thick));
    TEST_ASSERT_EQUAL_INT16(103, top);
    TEST_ASSERT_EQUAL_INT16(5, thick);
    // The minimum: gap 3 + thickness 4 = 7.
    TEST_ASSERT_TRUE(slate_underline_place(100, 107, 7, 4, &top, &thick));
    TEST_ASSERT_EQUAL_INT16(103, top);
    TEST_ASSERT_EQUAL_INT16(4, thick);
    // No room even for that: placed at the minimum, reported.
    TEST_ASSERT_FALSE(slate_underline_place(100, 105, 7, 4, &top, &thick));
    TEST_ASSERT_EQUAL_INT16(103, top);
    TEST_ASSERT_EQUAL_INT16(4, thick);
    // A wanted size already at the minimum is never squeezed further.
    TEST_ASSERT_FALSE(slate_underline_place(100, 105, 4, 3, &top, &thick));
    TEST_ASSERT_EQUAL_INT16(103, top);
    TEST_ASSERT_EQUAL_INT16(4, thick);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_every_value_0_to_99);
    RUN_TEST(test_self_symmetric_values_are_not_ambiguous);
    RUN_TEST(test_leading_zero_after_rotation_is_not_ambiguous);
    RUN_TEST(test_negative_values);
    RUN_TEST(test_underline_metrics_and_width);
    RUN_TEST(test_underline_placement_squeezes_the_gap_then_the_thickness);
    RUN_TEST(test_larger_values);
    return UNITY_END();
}
