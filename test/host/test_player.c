#include <string.h>

#include "slate_color.h"
#include "slate_game.h"
#include "slate_player.h"
#include "unity.h"

static slate_player_t pl;

void setUp(void)
{
    memset(&pl, 0, sizeof(pl));
    memset(pl.icons, SLATE_ICON_NONE, sizeof(pl.icons));
}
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

static void test_default_names(void)
{
    TEST_ASSERT_EQUAL_STRING("Rey", slate_player_default_name(0));
    TEST_ASSERT_EQUAL_STRING("Kylo Ren", slate_player_default_name(1));
    TEST_ASSERT_EQUAL_STRING("Osha", slate_player_default_name(2));
    TEST_ASSERT_EQUAL_STRING("Darth Sidious", slate_player_default_name(3));
    TEST_ASSERT_EQUAL_STRING("Rey", slate_player_default_name(4));
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        TEST_ASSERT_TRUE(strlen(slate_player_default_name(i)) <= SLATE_NAME_MAX);
    }
    TEST_ASSERT_EQUAL(16, SLATE_NAME_MAX);
}

static void expect_icons(const slate_player_t *p, uint8_t a, uint8_t b, uint8_t c)
{
    TEST_ASSERT_EQUAL_UINT8(a, p->icons[0]);
    TEST_ASSERT_EQUAL_UINT8(b, p->icons[1]);
    TEST_ASSERT_EQUAL_UINT8(c, p->icons[2]);
}

static void test_default_profiles(void)
{
    slate_player_t d[SLATE_MAX_PLAYERS];
    for (uint8_t i = 0; i < SLATE_MAX_PLAYERS; i++) {
        slate_player_default(&d[i], i);
        TEST_ASSERT_EQUAL_STRING("", d[i].name);
        TEST_ASSERT_TRUE(slate_player_is_valid(&d[i]));
    }
    expect_icons(&d[0], SLATE_ICON_VIGILANCE, SLATE_ICON_HEROISM, SLATE_ICON_NONE);
    expect_icons(&d[1], SLATE_ICON_COMMAND, SLATE_ICON_VILLAINY, SLATE_ICON_NONE);
    expect_icons(&d[2], SLATE_ICON_CUNNING, SLATE_ICON_HEROISM, SLATE_ICON_NONE);
    expect_icons(&d[3], SLATE_ICON_AGGRESSION, SLATE_ICON_VILLAINY, SLATE_ICON_NONE);
    const int presets[SLATE_MAX_PLAYERS] = { SLATE_PRESET_BLUE_BG, SLATE_PRESET_GREEN_TEXT,
                                             SLATE_PRESET_YELLOW_TEXT, SLATE_PRESET_RED_BG };
    for (int i = 0; i < SLATE_MAX_PLAYERS; i++) {
        TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_PRESETS[presets[i]].background, d[i].bg);
        TEST_ASSERT_EQUAL_HEX32(SLATE_COLOR_PRESETS[presets[i]].text, d[i].text);
        TEST_ASSERT_EQUAL_INT(presets[i], slate_color_find_preset(d[i].bg, d[i].text));
    }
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
    TEST_ASSERT_EQUAL(3, slate_player_display_name(&pl, 0, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Rey", buf);
    TEST_ASSERT_EQUAL(8, slate_player_display_name(&pl, 1, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Kylo Ren", buf);
    slate_player_display_name(&pl, 200, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("Rey", buf);
    TEST_ASSERT_EQUAL(13, slate_player_display_name(&pl, 3, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Darth Sidious", buf);
    strcpy(pl.name, "Jaina");
    TEST_ASSERT_EQUAL(5, slate_player_display_name(&pl, 0, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Jaina", buf);
}

static void test_display_name_small_buffer(void)
{
    char buf[9];
    TEST_ASSERT_EQUAL(0, slate_player_display_name(&pl, 1, buf, 8));    // "Kylo Ren" needs 9
    TEST_ASSERT_EQUAL(8, slate_player_display_name(&pl, 1, buf, 9));
    strcpy(pl.name, "Jaina");
    TEST_ASSERT_EQUAL(0, slate_player_display_name(&pl, 0, buf, 5));
    TEST_ASSERT_EQUAL(5, slate_player_display_name(&pl, 0, buf, 6));
}

static void test_icon_toggle_appends_in_pick_order(void)
{
    TEST_ASSERT_EQUAL_UINT8(0, slate_player_icon_count(&pl));
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_HEROISM));
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_VIGILANCE));
    expect_icons(&pl, SLATE_ICON_HEROISM, SLATE_ICON_VIGILANCE, SLATE_ICON_NONE);
    TEST_ASSERT_EQUAL_UINT8(2, slate_player_icon_count(&pl));
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_CUNNING));
    TEST_ASSERT_EQUAL_UINT8(3, slate_player_icon_count(&pl));
    expect_icons(&pl, SLATE_ICON_HEROISM, SLATE_ICON_VIGILANCE, SLATE_ICON_CUNNING);
}

static void test_icon_toggle_refuses_a_fourth_pick_and_bad_icons(void)
{
    slate_player_icon_toggle(&pl, 0);
    slate_player_icon_toggle(&pl, 1);
    slate_player_icon_toggle(&pl, 2);
    TEST_ASSERT_FALSE(slate_player_icon_toggle(&pl, 3));
    expect_icons(&pl, 0, 1, 2);
    TEST_ASSERT_FALSE(slate_player_icon_toggle(&pl, SLATE_ICON_COUNT));
    TEST_ASSERT_FALSE(slate_player_icon_toggle(&pl, SLATE_ICON_NONE));
    expect_icons(&pl, 0, 1, 2);
}

static void test_icon_toggle_removes_and_shifts_later_picks_forward(void)
{
    slate_player_icon_toggle(&pl, SLATE_ICON_COMMAND);
    slate_player_icon_toggle(&pl, SLATE_ICON_CUNNING);
    slate_player_icon_toggle(&pl, SLATE_ICON_HEROISM);
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_COMMAND));    // first
    expect_icons(&pl, SLATE_ICON_CUNNING, SLATE_ICON_HEROISM, SLATE_ICON_NONE);
    slate_player_icon_toggle(&pl, SLATE_ICON_VILLAINY);
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_HEROISM));    // middle
    expect_icons(&pl, SLATE_ICON_CUNNING, SLATE_ICON_VILLAINY, SLATE_ICON_NONE);
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_VILLAINY));   // last
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, SLATE_ICON_CUNNING));    // only one
    expect_icons(&pl, SLATE_ICON_NONE, SLATE_ICON_NONE, SLATE_ICON_NONE);
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
}

static void test_icon_toggle_allows_removing_when_full(void)
{
    slate_player_icon_toggle(&pl, 0);
    slate_player_icon_toggle(&pl, 1);
    slate_player_icon_toggle(&pl, 2);
    TEST_ASSERT_TRUE(slate_player_icon_toggle(&pl, 1));
    expect_icons(&pl, 0, 2, SLATE_ICON_NONE);
}

static void test_icon_rank(void)
{
    slate_player_icon_toggle(&pl, SLATE_ICON_CUNNING);
    slate_player_icon_toggle(&pl, SLATE_ICON_VIGILANCE);
    TEST_ASSERT_EQUAL_UINT8(1, slate_player_icon_rank(&pl, SLATE_ICON_CUNNING));
    TEST_ASSERT_EQUAL_UINT8(2, slate_player_icon_rank(&pl, SLATE_ICON_VIGILANCE));
    TEST_ASSERT_EQUAL_UINT8(0, slate_player_icon_rank(&pl, SLATE_ICON_HEROISM));
    TEST_ASSERT_EQUAL_UINT8(0, slate_player_icon_rank(&pl, SLATE_ICON_NONE));
}

static void test_is_valid(void)
{
    slate_player_default(&pl, 3);
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
    expect_icons(&pl, SLATE_ICON_AGGRESSION, SLATE_ICON_VILLAINY, SLATE_ICON_NONE);
    memset(pl.icons, SLATE_ICON_NONE, sizeof(pl.icons));
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));       // no icons is fine
    pl.icons[0] = SLATE_ICON_COUNT;
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.icons[0] = SLATE_ICON_NONE;
    pl.icons[1] = SLATE_ICON_COMMAND;                   // gap: not packed at the front
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.icons[0] = SLATE_ICON_COMMAND;                   // repeat
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.icons[1] = SLATE_ICON_NONE;
    TEST_ASSERT_TRUE(slate_player_is_valid(&pl));
    pl.bg = 0x1000000;
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.bg = 0;
    pl.text = 0x1000000;
    TEST_ASSERT_FALSE(slate_player_is_valid(&pl));
    pl.text = 0;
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
    RUN_TEST(test_default_names);
    RUN_TEST(test_default_profiles);
    RUN_TEST(test_default_out_of_range_uses_seat_zero);
    RUN_TEST(test_char_valid);
    RUN_TEST(test_append_and_backspace);
    RUN_TEST(test_append_rejections);
    RUN_TEST(test_trim);
    RUN_TEST(test_display_name);
    RUN_TEST(test_display_name_small_buffer);
    RUN_TEST(test_icon_toggle_appends_in_pick_order);
    RUN_TEST(test_icon_toggle_refuses_a_fourth_pick_and_bad_icons);
    RUN_TEST(test_icon_toggle_removes_and_shifts_later_picks_forward);
    RUN_TEST(test_icon_toggle_allows_removing_when_full);
    RUN_TEST(test_icon_rank);
    RUN_TEST(test_is_valid);
    return UNITY_END();
}
