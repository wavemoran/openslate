#include <string.h>

#include "slate_color.h"
#include "slate_game.h"
#include "slate_player.h"
#include "unity.h"

static slate_player_t pl;

void setUp(void) { memset(&pl, 0, sizeof(pl)); }
void tearDown(void) {}

static void test_icon_names(void)
{
    TEST_ASSERT_EQUAL_STRING("Vigilance", slate_icon_name(SLATE_ICON_VIGILANCE));
    TEST_ASSERT_EQUAL_STRING("Command", slate_icon_name(SLATE_ICON_COMMAND));
    TEST_ASSERT_EQUAL_STRING("Aggression", slate_icon_name(SLATE_ICON_AGGRESSION));
    TEST_ASSERT_EQUAL_STRING("Cunning", slate_icon_name(SLATE_ICON_CUNNING));
    TEST_ASSERT_EQUAL_STRING("Villainy", slate_icon_name(SLATE_ICON_VILLAINY));
    TEST_ASSERT_EQUAL_STRING("Heroism", slate_icon_name(SLATE_ICON_HEROISM));
    TEST_ASSERT_EQUAL_STRING("", slate_icon_name((slate_icon_t)SLATE_ICON_COUNT));
    TEST_ASSERT_EQUAL_STRING("", slate_icon_name((slate_icon_t)SLATE_ICON_NONE));
    TEST_ASSERT_EQUAL(6, SLATE_ICON_COUNT);
}

static void test_defaults_are_distinct_and_valid(void)
{
    slate_player_t d[SLATE_MAX_PLAYERS];
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        slate_player_default(&d[i], i);
        TEST_ASSERT_EQUAL_STRING("", d[i].name);
        TEST_ASSERT_TRUE(slate_player_is_valid(&d[i]));
        TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_PRESETS[1 + i].background, d[i].color);
        for (uint8_t j = 0; j < i; j++) {
            TEST_ASSERT_NOT_EQUAL(d[j].icon, d[i].icon);
            TEST_ASSERT_NOT_EQUAL(d[j].color, d[i].color);
        }
    }
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_VIGILANCE, d[0].icon);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_AGGRESSION, d[1].icon);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_COMMAND, d[2].icon);
    TEST_ASSERT_EQUAL_UINT8(SLATE_ICON_CUNNING, d[3].icon);
}

static void test_default_out_of_range_uses_seat_zero(void)
{
    slate_player_t a, b;
    slate_player_default(&a, 0);
    slate_player_default(&b, 9);
    TEST_ASSERT_EQUAL_MEMORY(&a, &b, sizeof(a));
}

static void test_char_valid(void)
{
    TEST_ASSERT_TRUE(slate_player_char_valid(' '));
    TEST_ASSERT_TRUE(slate_player_char_valid('~'));
    TEST_ASSERT_FALSE(slate_player_char_valid(0x1F));
    TEST_ASSERT_FALSE(slate_player_char_valid(0x7F));
    TEST_ASSERT_FALSE(slate_player_char_valid((char)0xC3));
    TEST_ASSERT_FALSE(slate_player_char_valid('\0'));
}

static void test_append_and_backspace(void)
{
    TEST_ASSERT_TRUE(slate_player_name_append(&pl, 'A'));
    TEST_ASSERT_TRUE(slate_player_name_append(&pl, ' '));
    TEST_ASSERT_TRUE(slate_player_name_append(&pl, 'b'));
    TEST_ASSERT_EQUAL_STRING("A b", pl.name);
    TEST_ASSERT_TRUE(slate_player_name_backspace(&pl));
    TEST_ASSERT_EQUAL_STRING("A ", pl.name);
    slate_player_name_clear(&pl);
    TEST_ASSERT_EQUAL_STRING("", pl.name);
    TEST_ASSERT_FALSE(slate_player_name_backspace(&pl));
}

static void test_append_rejections(void)
{
    TEST_ASSERT_FALSE(slate_player_name_append(&pl, ' '));    // leading space
    TEST_ASSERT_FALSE(slate_player_name_append(&pl, '\n'));
    TEST_ASSERT_FALSE(slate_player_name_append(&pl, (char)0xE9));
    TEST_ASSERT_EQUAL_STRING("", pl.name);
    for (int i = 0; i < SLATE_NAME_MAX; i++) {
        TEST_ASSERT_TRUE(slate_player_name_append(&pl, 'x'));
    }
    TEST_ASSERT_FALSE(slate_player_name_append(&pl, 'y'));
    TEST_ASSERT_EQUAL(SLATE_NAME_MAX, strlen(pl.name));
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
}

static void test_trim(void)
{
    strcpy(pl.name, "  Ann Lee  ");
    slate_player_name_trim(&pl);
    TEST_ASSERT_EQUAL_STRING("Ann Lee", pl.name);
    TEST_ASSERT_EQUAL_UINT8(0, (uint8_t)pl.name[8]);
    strcpy(pl.name, "     ");
    slate_player_name_trim(&pl);
    TEST_ASSERT_EQUAL_STRING("", pl.name);
    strcpy(pl.name, "ok");
    slate_player_name_trim(&pl);
    TEST_ASSERT_EQUAL_STRING("ok", pl.name);
}

static void test_display_name(void)
{
    char buf[SLATE_DISPLAY_NAME_MAX];
    TEST_ASSERT_EQUAL(2, slate_player_display_name(&pl, 0, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("P1", buf);
    slate_player_display_name(&pl, 3, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("P4", buf);
    slate_player_display_name(&pl, 200, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("P9", buf);
    strcpy(pl.name, "Jaina");
    TEST_ASSERT_EQUAL(5, slate_player_display_name(&pl, 0, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Jaina", buf);
}

static void test_display_name_small_buffer(void)
{
    char buf[8];
    TEST_ASSERT_EQUAL(0, slate_player_display_name(&pl, 0, buf, 2));
    strcpy(pl.name, "Jaina");
    TEST_ASSERT_EQUAL(0, slate_player_display_name(&pl, 0, buf, 5));
    TEST_ASSERT_EQUAL(5, slate_player_display_name(&pl, 0, buf, 6));
}

static void test_is_valid(void)
{
    slate_player_default(&pl, 1);
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
    pl.icon = SLATE_ICON_NONE;
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
    pl.icon = SLATE_ICON_COUNT;
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.icon = 0;
    pl.color = 0x1000000;
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.color = 0;
    strcpy(pl.name, " lead");
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    strcpy(pl.name, "trail ");
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    strcpy(pl.name, "bad\tchar");
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    memset(pl.name, 'a', sizeof(pl.name));    // no terminator
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    memset(pl.name, 0, sizeof(pl.name));
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_icon_names);
    RUN_TEST(test_defaults_are_distinct_and_valid);
    RUN_TEST(test_default_out_of_range_uses_seat_zero);
    RUN_TEST(test_char_valid);
    RUN_TEST(test_append_and_backspace);
    RUN_TEST(test_append_rejections);
    RUN_TEST(test_trim);
    RUN_TEST(test_display_name);
    RUN_TEST(test_display_name_small_buffer);
    RUN_TEST(test_is_valid);
    return UNITY_END();
}
