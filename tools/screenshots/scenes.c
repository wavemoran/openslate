// Scenes for the UI screenshots. Each scene starts from a clean slate (own
// process), builds a screen with the real UI code and saves a PNG named like
// its design in docs/design/screens/.
// Run: screenshots [--out DIR] [scene ...]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "counter.h"
#include "host_hw.h"
#include "orientation.h"
#include "render.h"
#include "slate_color.h"
#include "slate_history.h"
#include "slate_timer.h"
#include "ui.h"
#include "ui_card.h"
#include "ui_boot.h"

typedef struct {
    const char *name;
    bool (*run)(void);
} scene_t;

static bool scene_boot(void)
{
    render_begin();
    render_set_landscape(true);
    ui_boot_show();
    render_advance(100);
    return render_save("01-boot");
}


// ---- Counter helpers ----

static int s_failed;

static void check(bool ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "scene check failed: %s\n", what);
        s_failed = 1;
    }
}

static void rotate(lv_display_rotation_t rotation)
{
    render_set_rotation(rotation);
}

static int s_brightness = -1;   // the last backlight value the UI asked for

static void brightness_hook(int percent)
{
    s_brightness = percent;
}

// The settings' preset for a player count, for the scene to change and store.
typedef struct {
    slate_settings_t settings;
    slate_preset_t *preset;
} edit_t;

static void edit_begin(edit_t *edit, uint8_t players)
{
    edit->settings = *counter_settings();
    edit->preset = slate_settings_preset(&edit->settings, players);
}

static void edit_commit(edit_t *edit)
{
    check(counter_set_settings(&edit->settings, render_now()), "valid settings");
}

static void set_icons(edit_t *edit, uint8_t seat, uint8_t a, uint8_t b, uint8_t c)
{
    slate_player_t *p = &edit->preset->players[seat];
    p->icons[0] = a;
    p->icons[1] = b;
    p->icons[2] = c;
}

static void set_color(edit_t *edit, uint8_t seat, slate_preset_id_t id)
{
    edit->preset->players[seat].bg = SLATE_COLOR_PRESETS[id].background;
    edit->preset->players[seat].text = SLATE_COLOR_PRESETS[id].text;
}

static void set_name(edit_t *edit, uint8_t seat, const char *name)
{
    snprintf(edit->preset->players[seat].name, sizeof(edit->preset->players[seat].name), "%s", name);
}

// A new game with the given settings, before the UI exists.
static void game_begin(uint8_t players)
{
    render_begin();
    host_battery_set(80);
    counter_init();
    counter_new_game(players, render_now());
}

static void ui_up(void)
{
    ui_set_brightness_fn(brightness_hook);
    ui_start(render_indev(), rotate);
    render_advance(100);
}

// Start the timer now and jump so the hub or pill reads 41:08 once the UI's
// one-second tick has run (it runs at the jump). The taps after it must take
// less than a second, so the displayed second does not move on.
#define TIMER_41_08_JUMP_MS (13 * 60 * 1000 + 52 * 1000 + 500)

static void timer_running_at_41_08(void)
{
    counter_timer_toggle(render_now());
}

static void jump_to_41_08(void)
{
    render_jump(TIMER_41_08_JUMP_MS);
}

// Taps through the real input path. x, y are screen pixels.
static void taps(int32_t x, int32_t y, int count)
{
    for (int i = 0; i < count; i++) {
        touch_tap(x, y, 150);   // the tap flash (120 ms) is over
    }
}

// ---- Counter scenes ----

static bool scene_counter_1p(void)
{
    game_begin(1);
    edit_t edit;
    edit_begin(&edit, 1);
    set_icons(&edit, 0, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_NONE);
    edit_commit(&edit);
    counter_adjust(0, 14, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(360, 150, 3);   // the plus half: 14 -> 17, running change +3
    check(counter_game()->damage[0] == 17, "1P damage 17");
    return render_save("02-counter-1p") && !s_failed;
}

static bool scene_counter_2p(void)
{
    game_begin(2);
    edit_t edit;
    edit_begin(&edit, 2);
    set_icons(&edit, 0, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_NONE);
    set_icons(&edit, 1, SLATE_ICON_HEROISM, SLATE_ICON_CUNNING, SLATE_ICON_AGGRESSION);
    set_color(&edit, 1, SLATE_PRESET_RED_BG);
    set_name(&edit, 1, "Cassian");
    edit_commit(&edit);
    counter_adjust(0, 9, render_now());
    counter_adjust(1, 12, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(260, 380, 2);   // P2 (bottom, upright) plus half: 12 -> 14, change +2
    check(counter_game()->damage[1] == 14, "2P P2 damage 14");
    return render_save("03-counter-2p") && !s_failed;
}

static void four_player_setup(edit_t *edit)
{
    edit_begin(edit, 4);
    set_icons(edit, 0, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_NONE);
    set_icons(edit, 1, SLATE_ICON_VILLAINY, SLATE_ICON_VIGILANCE, SLATE_ICON_NONE);
    set_icons(edit, 2, SLATE_ICON_HEROISM, SLATE_ICON_CUNNING, SLATE_ICON_AGGRESSION);
    set_icons(edit, 3, SLATE_ICON_HEROISM, SLATE_ICON_NONE, SLATE_ICON_NONE);
    edit_commit(edit);
}

static bool scene_counter_4p(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    counter_adjust(0, 12, render_now());
    counter_adjust(1, 4, render_now());
    counter_adjust(2, 18, render_now());
    counter_adjust(3, 4, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(290, 100, 3);   // P2 (far right, turned) plus half is the screen's left: 4 -> 7, change +3
    check(counter_game()->damage[1] == 7, "4P P2 damage 7");
    return render_save("05-counter-4p") && !s_failed;
}

// Three players: the 4P board with the near-left seat empty.
static bool scene_counter_3p(void)
{
    game_begin(3);
    edit_t edit;
    edit_begin(&edit, 3);
    set_icons(&edit, 0, SLATE_ICON_COMMAND, SLATE_ICON_VILLAINY, SLATE_ICON_NONE);
    set_icons(&edit, 1, SLATE_ICON_VILLAINY, SLATE_ICON_VIGILANCE, SLATE_ICON_NONE);
    set_icons(&edit, 2, SLATE_ICON_HEROISM, SLATE_ICON_CUNNING, SLATE_ICON_AGGRESSION);
    edit_commit(&edit);
    counter_adjust(0, 21, render_now());
    counter_adjust(1, 5, render_now());
    counter_adjust(2, 16, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(60, 60, 2);   // P1 (far left, turned) plus half is the screen's right: +2
    taps(120, 250, 1);  // the empty seat: not a counting target
    check(counter_game()->damage[0] == 23, "3P P1 damage 23");
    return render_save("counter-3p") && !s_failed;
}

// The hub past the end of the timer: +03:12 in OVERTIME.
static bool scene_hub_overtime(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    counter_adjust(0, 12, render_now());
    counter_adjust(1, 7, render_now());
    counter_adjust(2, 18, render_now());
    counter_adjust(3, 4, render_now());
    timer_running_at_41_08();
    ui_up();
    render_jump(55 * 60 * 1000 + (3 * 60 + 12) * 1000 + 300);
    render_advance(100);
    return render_save("hub-overtime") && !s_failed;
}

// The hub with the timer off shows the mark.
static bool scene_hub_timer_off(void)
{
    game_begin(2);
    counter_set_timer_enabled(false, render_now());
    ui_up();
    return render_save("hub-timer-off") && !s_failed;
}

// Holding the hub: the outline fills VIOLET over the hold time (here a bit over half).
static bool scene_hub_hold(void)
{
    game_begin(4);
    ui_up();
    touch_down(240 + 20, 150 + 14);   // the near right half of the hub: P3 opens
    render_advance(250);
    bool ok = render_save("hub-hold");
    touch_up();
    render_advance(100);
    return ok && !s_failed;
}

// A tap on the hub or on a name shows the hint facing that player.
static bool scene_hint_hub(void)
{
    game_begin(4);
    ui_up();
    touch_tap(220, 145, 100);    // the far left half of the hub: P1, turned
    return render_save("hint-hub") && !s_failed;
}

static bool scene_hint_name(void)
{
    game_begin(4);
    ui_up();
    touch_tap(120, 142, 100);   // P1's name (far left, turned)
    return render_save("hint-name") && !s_failed;
}

// Holding the 1P menu button asks for the ring; a tap shows the hint.
static bool scene_hint_menu(void)
{
    game_begin(1);
    ui_up();
    touch_tap(446, 286, 100);
    return render_save("hint-menu") && !s_failed;
}

// ---- Ring menu ----

// Change history for the ring scenes: spaced so no two changes combine.
static void history_changes(uint8_t player, int count, int16_t each, int *step)
{
    for (int i = 0; i < count; i++) {
        counter_adjust(player, each, render_now() + (uint32_t)(++*step) * 20000u);
    }
}

// 4P with 18 history entries: damage 12, 7, 18, 4.
static void ring_board_4p(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    int step = 0;
    history_changes(0, 6, 2, &step);
    history_changes(1, 3, 2, &step);
    history_changes(1, 1, 1, &step);   // 7 in four changes
    history_changes(2, 6, 3, &step);
    history_changes(3, 2, 2, &step);
    timer_running_at_41_08();
    ui_up();
    render_jump(TIMER_41_08_JUMP_MS - 300);   // the hold takes about 0.5 s: the ring opens on 41:08
}

static const lv_point_t HUB_NEAR_4P = { 260, 164 };   // P3, near right
static const lv_point_t HUB_FAR_4P = { 220, 150 };    // P1, far left

static void open_ring_at(lv_point_t p)
{
    // The indev reads every ~40 ms here, so a hold must last a bit over UI_HOLD_MS.
    touch_hold(p.x, p.y, 600, 50);
}

// The state of the design 06: the 4P board dimmed, opened by a near seat, History pressed.
static bool scene_ring_menu(void)
{
    ring_board_4p();
    open_ring_at(HUB_NEAR_4P);
    check(counter_game()->damage[2] == 18 && slate_history_count(counter_history()) == 18, "ring board state");
    touch_down(240, 47);   // History
    render_advance(100);
    return render_save("06-ring-menu") && !s_failed;
}

// A far seat opens it: the ring is turned 180. Settings (at the top then) is held.
static bool scene_ring_far(void)
{
    ring_board_4p();
    open_ring_at(HUB_FAR_4P);
    touch_tap(240, 270, 100);   // the ring's History sector is at the bottom now: opens the History placeholder card (the ring closes)
    check(ui_back(), "the card is open");
    check(!ui_back(), "back is on the board, nothing left");
    open_ring_at(HUB_FAR_4P);
    touch_down(240, 275);   // the far ring's History, at the bottom
    render_advance(100);
    return render_save("ring-far") && !s_failed;
}

static bool scene_ring_2p(void)
{
    game_begin(2);
    counter_adjust(0, 9, render_now());
    counter_adjust(1, 12, render_now() + 20000u);
    timer_running_at_41_08();
    ui_up();
    render_jump(TIMER_41_08_JUMP_MS - 300);
    open_ring_at((lv_point_t){ 160, 236 });   // P1, far (turned): just above the hub
    return render_save("ring-2p") && !s_failed;
}

// A sector held: the pressed fill follows the finger onto the sector and goes
// when it slides off; a tap on the center closes.
static bool scene_ring_pressed(void)
{
    ring_board_4p();
    open_ring_at(HUB_NEAR_4P);
    touch_down(330, 100);   // Timer
    render_advance(100);
    bool ok = render_save("ring-pressed");
    touch_move(330, 240);   // slides onto Game setup: Timer's fill goes, nothing is pressed there
    render_advance(60);
    touch_up();
    render_advance(60);
    check(ui_back(), "ring still open after a slide-off");
    open_ring_at(HUB_NEAR_4P);
    touch_tap(240, 160, 100);   // the center closes
    check(!ui_back(), "center closed the ring");
    open_ring_at(HUB_NEAR_4P);
    touch_tap(20, 20, 100);     // outside the ring closes
    check(!ui_back(), "outside closed the ring");
    return ok && !s_failed;
}

// ---- Cards ----

// Open a card straight from the board, as the ring does for `seat`.
static void card_at(ui_card_t card, uint8_t seat)
{
    ui_open_card(card, seat);
    render_advance(100);
}

static void timer_41_08_board(uint8_t players)
{
    game_begin(players);
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
}

static bool scene_reset_card(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_RESET, 2);
    return render_save("08-reset-card") && !s_failed;
}

static bool scene_reset_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_RESET, 1);
    return render_save("reset-portrait") && !s_failed;
}

static bool scene_game_setup(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, 2);
    return render_save("09-game-setup") && !s_failed;
}

static bool scene_game_setup_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, 1);
    return render_save("10-game-setup-portrait") && !s_failed;
}

// The 3P tile is selected: the 4P board with the near-left seat empty.
static bool scene_game_setup_3p(void)
{
    game_begin(3);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, 2);
    return render_save("game-setup-3p") && !s_failed;
}

static bool scene_timer_card(void)
{
    timer_41_08_board(4);
    card_at(UI_CARD_TIMER, 2);
    return render_save("12-timer-card") && !s_failed;
}

static bool scene_timer_portrait(void)
{
    timer_41_08_board(2);
    card_at(UI_CARD_TIMER, 1);
    return render_save("timer-portrait") && !s_failed;
}

// Past the end: +03:12 in OVERTIME. The card ticks the time label by itself.
static bool scene_timer_overtime(void)
{
    game_begin(4);
    timer_running_at_41_08();
    ui_up();
    card_at(UI_CARD_TIMER, 2);
    render_jump(55 * 60 * 1000 + (3 * 60 + 12) * 1000 + 300);   // the card's tick runs at the jump
    render_advance(100);
    return render_save("timer-overtime") && !s_failed;
}

static bool scene_settings_card(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_SETTINGS, 2);
    return render_save("14-settings-card") && !s_failed;
}

static bool scene_settings_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_SETTINGS, 1);
    return render_save("settings-portrait") && !s_failed;
}

// A card opened by a far seat (P1, 180 degrees) through the real ring: the far
// ring's Timer sector, then back to the board with the board's rotation.
static bool scene_card_far(void)
{
    timer_41_08_board(4);
    open_ring_at(HUB_FAR_4P);
    touch_tap(154, 217, 150);   // Timer in the far ring
    check(ui_card_is_open(), "the card opened");
    // The screenshot is the UI's own frame (upright for the player); the facing
    // is the display rotation.
    check(lv_display_get_rotation(NULL) == BOARD_LANDSCAPE_ROTATION_FAR, "far card: opposite landscape");
    bool ok = render_save("card-far");
    check(ui_back(), "back");
    check(lv_display_get_rotation(NULL) == BOARD_LANDSCAPE_ROTATION, "board: normal landscape");
    return ok && !s_failed;
}

// 2P: P1 (far) gets portrait 180, P2 (near) portrait 0; 1P is the normal landscape.
static bool scene_card_facing_2p(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_SETTINGS, 0);
    check(lv_display_get_rotation(NULL) == LV_DISPLAY_ROTATION_180, "P1: portrait 180");
    check(lv_display_get_horizontal_resolution(NULL) == 320, "portrait card");
    bool ok = render_save("card-far-2p");
    check(ui_back(), "back");
    card_at(UI_CARD_SETTINGS, 1);
    check(lv_display_get_rotation(NULL) == LV_DISPLAY_ROTATION_0, "P2: portrait 0");
    check(ui_back() && !ui_back(), "back to the board");
    return ok && !s_failed;
}

static bool scene_power_off(void)
{
    game_begin(4);
    ui_up();
    ui_power_off_show(0.7f);
    render_advance(100);
    bool ok = render_save("17-power-off");
    ui_power_off_hide();
    render_advance(100);
    return ok && !s_failed;
}

static bool scene_charging(void)
{
    game_begin(4);
    ui_up();
    ui_charging_show(62, true);
    render_advance(100);
    check(s_brightness == 10, "charging dims to 10 %");
    bool ok = render_save("18-charging");
    render_advance(1000);   // the next segment blinks on
    ok = ok && render_save("charging-blink");
    ui_charging_hide();
    check(s_brightness == counter_settings()->brightness, "brightness restored");
    return ok && !s_failed;
}

// Hold the hub, Reset, Reset game: the board shows zeros again.
static bool scene_reset_e2e(void)
{
    ring_board_4p();
    open_ring_at(HUB_NEAR_4P);
    touch_tap(154, 100, 150);   // Reset, upper left of the ring
    check(ui_card_is_open(), "reset card open");
    touch_tap(320, 280, 200);   // Reset game
    check(!ui_card_is_open(), "back on the board");
    check(counter_game()->damage[0] == 0 && counter_game()->damage[2] == 0, "damage cleared");
    check(slate_history_count(counter_history()) == 0, "history cleared");
    check(!slate_timer_running(counter_timer()), "timer paused");
    check(counter_game()->player_count == 4, "players kept");
    return render_save("reset-e2e") && !s_failed;
}

// Cancel and the back button return to the board without changing anything.
static bool scene_reset_cancel(void)
{
    ring_board_4p();
    open_ring_at(HUB_NEAR_4P);
    touch_tap(154, 100, 150);
    touch_tap(80, 280, 200);   // Cancel
    check(!ui_card_is_open() && counter_game()->damage[2] == 18, "cancel keeps the game");
    open_ring_at(HUB_NEAR_4P);
    touch_tap(154, 100, 150);
    touch_tap(30, 33, 200);    // the back button
    check(!ui_card_is_open() && counter_game()->damage[2] == 18, "back keeps the game");
    return render_save("reset-cancel") && !s_failed;
}

// Game setup: pick 2 players and bottom / top counting, Start.
static bool scene_setup_start(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, 2);
    touch_tap(187, 116, 150);   // the 2 tile
    touch_tap(400, 198, 150);   // bottom / top
    touch_tap(378, 34, 250);    // Start
    check(!ui_card_is_open(), "setup closed");
    check(counter_game()->player_count == 2, "2 players");
    check(counter_settings()->player_count == 2, "2 saved as last used");
    check(counter_counting_mode() == SLATE_COUNT_BOTTOM_TOP, "counting mode saved");
    return render_save("setup-start") && !s_failed;
}

// Timer card: Pause, length +5 and -5, Timer off and on.
static bool scene_timer_edit(void)
{
    timer_41_08_board(4);
    card_at(UI_CARD_TIMER, 2);
    touch_tap(124, 235, 200);   // Pause
    check(!slate_timer_running(counter_timer()), "paused");
    touch_tap(432, 145, 200);   // +5
    check(counter_settings()->timer_minutes == 60, "60 min");
    touch_tap(268, 145, 200);   // -5
    touch_tap(268, 145, 200);
    check(counter_settings()->timer_minutes == 50, "50 min");
    touch_tap(410, 235, 200);   // Timer off
    check(!counter_settings()->timer_enabled, "timer off");
    bool ok = render_save("timer-off");
    touch_tap(410, 235, 200);   // Timer on
    check(counter_settings()->timer_enabled, "timer on");
    return ok && !s_failed;
}

// Settings: brightness, auto-off to Off, battery, hold step.
static bool scene_settings_edit(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_SETTINGS, 2);
    touch_tap(204, 111, 150);   // brightness +
    check(counter_settings()->brightness == 70 && s_brightness == 70, "brightness 70, live");
    for (int i = 0; i < 6; i++) {
        touch_tap(276, 111, 150);   // auto-off -: 5, 2, 1, Off
    }
    check(!counter_settings()->auto_off_enabled, "auto-off off");
    touch_tap(438, 111, 150);   // auto-off +: back on
    check(counter_settings()->auto_off_enabled, "auto-off on");
    touch_tap(124, 187, 150);   // battery: Icon
    check(counter_settings()->battery_display == SLATE_BATTERY_DISPLAY_ICON, "battery icon");
    touch_tap(410, 187, 150);   // hold step 5
    check(counter_settings()->repeat_step == 5, "hold step 5");
    return render_save("settings-edit") && !s_failed;
}

static const scene_t SCENES[] = {
    { "08-reset-card", scene_reset_card },
    { "reset-portrait", scene_reset_portrait },
    { "09-game-setup", scene_game_setup },
    { "10-game-setup-portrait", scene_game_setup_portrait },
    { "game-setup-3p", scene_game_setup_3p },
    { "12-timer-card", scene_timer_card },
    { "timer-portrait", scene_timer_portrait },
    { "timer-overtime", scene_timer_overtime },
    { "14-settings-card", scene_settings_card },
    { "settings-portrait", scene_settings_portrait },
    { "card-far", scene_card_far },
    { "card-far-2p", scene_card_facing_2p },
    { "17-power-off", scene_power_off },
    { "18-charging", scene_charging },
    { "reset-e2e", scene_reset_e2e },
    { "reset-cancel", scene_reset_cancel },
    { "setup-start", scene_setup_start },
    { "timer-edit", scene_timer_edit },
    { "settings-edit", scene_settings_edit },
    { "01-boot", scene_boot },
    { "02-counter-1p", scene_counter_1p },
    { "03-counter-2p", scene_counter_2p },
    { "05-counter-4p", scene_counter_4p },
    { "counter-3p", scene_counter_3p },
    { "hub-overtime", scene_hub_overtime },
    { "hub-timer-off", scene_hub_timer_off },
    { "hub-hold", scene_hub_hold },
    { "hint-hub", scene_hint_hub },
    { "hint-name", scene_hint_name },
    { "hint-menu", scene_hint_menu },
    { "06-ring-menu", scene_ring_menu },
    { "ring-far", scene_ring_far },
    { "ring-2p", scene_ring_2p },
    { "ring-pressed", scene_ring_pressed },
};

#define SCENE_COUNT (sizeof(SCENES) / sizeof(SCENES[0]))

static int run_scene(const scene_t *scene)
{
    fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
        _exit(scene->run() ? 0 : 1);
    }
    int status = 0;
    if (pid < 0 || waitpid(pid, &status, 0) < 0) {
        return 1;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    int first = 1;
    if (argc > 2 && strcmp(argv[1], "--out") == 0) {
        render_set_output(argv[2]);
        first = 3;
    }
    int failed = 0;
    if (first >= argc) {
        for (size_t i = 0; i < SCENE_COUNT; i++) {
            failed |= run_scene(&SCENES[i]);
        }
    }
    for (int a = first; a < argc; a++) {
        bool found = false;
        for (size_t i = 0; i < SCENE_COUNT; i++) {
            if (strcmp(argv[a], SCENES[i].name) == 0) {
                failed |= run_scene(&SCENES[i]);
                found = true;
            }
        }
        if (!found) {
            fprintf(stderr, "unknown scene %s\n", argv[a]);
            failed = 1;
        }
    }
    return failed;
}
