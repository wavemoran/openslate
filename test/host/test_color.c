#include <string.h>

#include "slate_color.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_preset_table(void)
{
    TEST_ASSERT_EQUAL(9, SLATE_COLOR_PRESET_COUNT);
    const char *names[] = { "Default", "Blue", "Green", "Red", "Yellow",
                            "Blue text", "Green text", "Red text", "Yellow text" };
    uint32_t backgrounds[] = { 0x000000, 0x3B8FC9, 0x22A05A, 0xC8372D, 0xE0B43C,
                               0x000000, 0x000000, 0x000000, 0x000000 };
    uint32_t texts[] = { 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x000000,
                         0x4FA8E0, 0x3FC07A, 0xE5534B, 0xE8C04A };
    for (int i = 0; i < SLATE_COLOR_PRESET_COUNT; i++) {
        TEST_ASSERT_EQUAL_STRING(names[i], SLATE_COLOR_PRESETS[i].name);
        TEST_ASSERT_EQUAL_HEX32(backgrounds[i], SLATE_COLOR_PRESETS[i].background);
        TEST_ASSERT_EQUAL_HEX32(texts[i], SLATE_COLOR_PRESETS[i].text);
    }
    TEST_ASSERT_EQUAL(0, SLATE_PRESET_DEFAULT);
    TEST_ASSERT_EQUAL(8, SLATE_PRESET_YELLOW_TEXT);
}

static void test_find_preset(void)
{
    for (int i = 0; i < SLATE_COLOR_PRESET_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT(i, slate_color_find_preset(SLATE_COLOR_PRESETS[i].background,
                                                         SLATE_COLOR_PRESETS[i].text));
    }
    TEST_ASSERT_EQUAL_INT(-1, slate_color_find_preset(0x108583, 0xE8C04A));    // custom
    TEST_ASSERT_EQUAL_INT(-1, slate_color_find_preset(0x000000, 0x123456));
    TEST_ASSERT_EQUAL_INT(-1, slate_color_find_preset(0x3B8FC9, 0x000000));
}

static void test_counter_text_is_bone_only_for_the_default_preset(void)
{
    TEST_ASSERT_EQUAL_HEX32(0xECEBF5, SLATE_COLOR_DEFAULT_TEXT_COUNTER);
    TEST_ASSERT_EQUAL_HEX32(0xECEBF5, slate_color_counter_text(0x000000, 0xFFFFFF));
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, slate_color_counter_text(0x3B8FC9, 0xFFFFFF));
    TEST_ASSERT_EQUAL_HEX32(0xE8C04A, slate_color_counter_text(0x000000, 0xE8C04A));
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, slate_color_counter_text(0x108583, 0xFFFFFF));
}

static void test_swatch_grid_is_9_by_3_row_major_from_the_design(void)
{
    TEST_ASSERT_EQUAL(9, SLATE_COLOR_SWATCH_COLS);
    TEST_ASSERT_EQUAL(3, SLATE_COLOR_SWATCH_ROWS);
    TEST_ASSERT_EQUAL(27, SLATE_COLOR_SWATCH_COUNT);
    const uint32_t want[27] = {
        0x000000, 0x831410, 0x834810, 0x836D10, 0x108539, 0x108583, 0x105083, 0x411483, 0x831452,
        0x5A5A6E, 0xCD2C29, 0xCD7529, 0xCDAA29, 0x29CA62, 0x29CAC5, 0x2981CD, 0x6A2CCD, 0xCD2C83,
        0xFFFFFF, 0xE6898B, 0xE6B68B, 0xE6D28B, 0x8BE6A4, 0x8BE6E6, 0x8BBAE6, 0xAC89E6, 0xE689BD,
    };
    for (int i = 0; i < 27; i++) {
        TEST_ASSERT_EQUAL_HEX32(want[i], SLATE_COLOR_SWATCHES[i]);
    }
    // Neutrals down column 0.
    TEST_ASSERT_EQUAL_HEX32(0x000000, SLATE_COLOR_SWATCHES[0 * SLATE_COLOR_SWATCH_COLS]);
    TEST_ASSERT_EQUAL_HEX32(0x5A5A6E, SLATE_COLOR_SWATCHES[1 * SLATE_COLOR_SWATCH_COLS]);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, SLATE_COLOR_SWATCHES[2 * SLATE_COLOR_SWATCH_COLS]);
}

static void test_to_rgb565(void)
{
    TEST_ASSERT_EQUAL_HEX16(0x0000, slate_color_to_rgb565(0x000000));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, slate_color_to_rgb565(0xFFFFFF));
    TEST_ASSERT_EQUAL_HEX16(0xF800, slate_color_to_rgb565(0xFF0000));
    TEST_ASSERT_EQUAL_HEX16(0x07E0, slate_color_to_rgb565(0x00FF00));
    TEST_ASSERT_EQUAL_HEX16(0x001F, slate_color_to_rgb565(0x0000FF));
    TEST_ASSERT_EQUAL_HEX16(0x8410, slate_color_to_rgb565(0x808080));
    // Low bits are dropped: 0x07 -> 0, 0x03 -> 0, 0x07 -> 0.
    TEST_ASSERT_EQUAL_HEX16(0x0000, slate_color_to_rgb565(0x070307));
}

static void test_snap565_expands_by_bit_replication(void)
{
    TEST_ASSERT_EQUAL_HEX32(0x000000, slate_color_snap565(0x000000));
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, slate_color_snap565(0xFFFFFF));
    TEST_ASSERT_EQUAL_HEX32(0xFF0000, slate_color_snap565(0xFF0000));
    TEST_ASSERT_EQUAL_HEX32(0x00FF00, slate_color_snap565(0x00FF00));
    TEST_ASSERT_EQUAL_HEX32(0x0000FF, slate_color_snap565(0x0000FF));
    // 0x831410: r 0x83>>3 = 16 -> 0x84; g 0x14>>2 = 5 -> 0x14; b 0x10>>3 = 2 -> 0x10.
    TEST_ASSERT_EQUAL_HEX32(0x841410, slate_color_snap565(0x831410));
}

static void test_snap565_is_idempotent_and_matches_rgb565(void)
{
    for (int i = 0; i < SLATE_COLOR_SWATCH_COUNT; i++) {
        const uint32_t once = slate_color_snap565(SLATE_COLOR_SWATCHES[i]);
        TEST_ASSERT_EQUAL_HEX32(once, slate_color_snap565(once));
        TEST_ASSERT_EQUAL_HEX16(slate_color_to_rgb565(SLATE_COLOR_SWATCHES[i]),
                                slate_color_to_rgb565(once));
    }
}

static void test_readable_text_extremes(void)
{
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_WHITE, slate_color_readable_text(SLATE_COLOR_BLACK));
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_BLACK, slate_color_readable_text(SLATE_COLOR_WHITE));
}

// Expected values from WCAG 2 contrast ratios.
static void test_readable_text_presets_and_primaries(void)
{
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_WHITE, slate_color_readable_text(0xC8372D));
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_BLACK, slate_color_readable_text(0xE0B43C));
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_WHITE, slate_color_readable_text(0x0000FF));
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_BLACK, slate_color_readable_text(0x00FF00));
}

static void test_readable_text_grays(void)
{
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_BLACK, slate_color_readable_text(0x808080));
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_BLACK, slate_color_readable_text(0x767676));
    TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_WHITE, slate_color_readable_text(0x595959));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_preset_table);
    RUN_TEST(test_find_preset);
    RUN_TEST(test_counter_text_is_bone_only_for_the_default_preset);
    RUN_TEST(test_swatch_grid_is_9_by_3_row_major_from_the_design);
    RUN_TEST(test_to_rgb565);
    RUN_TEST(test_snap565_expands_by_bit_replication);
    RUN_TEST(test_snap565_is_idempotent_and_matches_rgb565);
    RUN_TEST(test_readable_text_extremes);
    RUN_TEST(test_readable_text_presets_and_primaries);
    RUN_TEST(test_readable_text_grays);
    return UNITY_END();
}
