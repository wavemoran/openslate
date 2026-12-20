// Scenes for the UI screenshots. Each scene starts from a clean slate (own
// process), builds a screen with the real UI code and saves a PNG named like
// its design in docs/design/screens/.
// Run: screenshots [--out DIR] [scene ...]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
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
#include "ui_internal.h"
#include "ui_boot.h"
#include "src/display/lv_display_private.h"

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

// The default seats since the owner's 2026-11-30 decision (SPEC section 3).
// 4P: near-left, near-right, far-left, far-right. 2P: near (bottom), far (top).
enum {
    SEAT_P1 = 0,   // P1 Rey: 4P/3P near-left, 2P near
    SEAT_P2 = 1,   // P2 Kylo Ren: 4P/3P near-right, 2P far
    SEAT_P3 = 2,   // P3 Osha: far-left
    SEAT_P4 = 3,   // P4 Darth Sidious: far-right (empty in 3P)
};
#define SEAT_NEAR_4P  SEAT_P2     // a near seat for a card opened from the board
#define SEAT_NEAR_2P  0            // 2P near (bottom, portrait 0)
#define SEAT_FAR_2P   1            // 2P far (top, portrait 180)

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
    ui_start(render_indevs(), rotate);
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
    // The design's 1P player is Dedra on the default colors (the default P1 is Rey, blue).
    set_name(&edit, 0, "Dedra");
    set_color(&edit, 0, SLATE_PRESET_DEFAULT);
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
    // The design's 2P board: Dedra on the default colors at the top, Cassian (red) at the bottom.
    // The default seats are Rey and Kylo Ren (see scene_counter_2p_defaults); both are set here to match the design.
    edit_t edit;
    edit_begin(&edit, 2);
    set_name(&edit, SEAT_FAR_2P, "Dedra");
    set_color(&edit, SEAT_FAR_2P, SLATE_PRESET_DEFAULT);
    set_icons(&edit, SEAT_FAR_2P, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_NONE);
    set_name(&edit, SEAT_NEAR_2P, "Cassian");
    set_color(&edit, SEAT_NEAR_2P, SLATE_PRESET_RED_BG);
    set_icons(&edit, SEAT_NEAR_2P, SLATE_ICON_HEROISM, SLATE_ICON_CUNNING, SLATE_ICON_AGGRESSION);
    edit_commit(&edit);
    counter_adjust(SEAT_NEAR_2P, 12, render_now());   // Cassian, bottom, upright
    counter_adjust(SEAT_FAR_2P, 9, render_now());     // top, upside down
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(260, 380, 2);   // the near seat (bottom, upright) plus half: 12 -> 14, change +2
    check(counter_game()->damage[SEAT_NEAR_2P] == 14, "2P near damage 14");
    return render_save("03-counter-2p") && !s_failed;
}

// The default 2P board: Rey (blue) at the bottom, upright; Kylo Ren (green text) at the top, turned.
static bool scene_counter_2p_defaults(void)
{
    game_begin(2);
    counter_adjust(SEAT_NEAR_2P, 12, render_now());
    counter_adjust(SEAT_FAR_2P, 9, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    return render_save("counter-2p-defaults") && !s_failed;
}

// Counting by hold and by moved presses on the near seat of the 2P board (bottom,
// upright; plus half to the right of x = 240). A hold is one +/-5, nothing more
// while the finger stays down; a drag counts as a tap at its start half.
static bool scene_counter_hold(void)
{
    game_begin(2);
    counter_adjust(SEAT_NEAR_2P, 12, render_now());
    ui_up();
    render_advance(500);
    const uint8_t *damage = &counter_game()->damage[SEAT_NEAR_2P];

    touch_down(300, 380);          // hold on the plus half
    render_advance(300);
    check(*damage == 12, "no change before the hold time");
    render_advance(300);           // 600 ms down
    check(*damage == 17, "hold: +5");
    render_advance(300);
    bool ok = render_save("counter-hold");   // finger still down: the number reads 17, the change +5
    render_advance(3000);          // still down: no repeat
    check(*damage == 17, "no repeat while held");
    touch_up();
    render_advance(200);
    check(*damage == 17, "release after a hold changes nothing");

    touch_down(100, 380);          // hold on the minus half
    render_advance(600);
    touch_up();
    render_advance(200);
    check(*damage == 12, "hold: -5");

    touch_down(300, 380);          // a short press that wanders onto the minus half: +1 at its start
    render_advance(40);
    touch_move(120, 330);
    render_advance(40);
    touch_move(100, 300);
    render_advance(40);
    touch_up();
    render_advance(200);
    check(*damage == 13, "moved short press: +1 at the start half");

    touch_down(100, 380);          // a hold that drifts across: -5 at its start half
    render_advance(100);
    touch_move(300, 330);
    render_advance(500);
    touch_up();
    render_advance(200);
    check(*damage == 8, "moved hold: -5 at the start half");

    for (int i = 0; i < 3; i++) {  // clamps at 0
        touch_down(100, 380);
        render_advance(600);
        touch_up();
        render_advance(200);
    }
    check(*damage == 0, "clamped at 0");
    return ok && !s_failed;
}

static void four_player_setup(edit_t *edit)
{
    edit_begin(edit, 4);   // the default players: Rey, Kylo Ren, Osha, Darth Sidious
    edit_commit(edit);
}

static bool scene_counter_4p(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    counter_adjust(SEAT_P3, 12, render_now());
    counter_adjust(SEAT_P4, 4, render_now());
    counter_adjust(SEAT_P1, 18, render_now());
    counter_adjust(SEAT_P2, 4, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(290, 100, 3);   // Darth Sidious (far right, turned) plus half is the screen's left: 4 -> 7, change +3
    check(counter_game()->damage[SEAT_P4] == 7, "4P P4 damage 7");
    return render_save("05-counter-4p") && !s_failed;
}

// Three players: the 4P board with the far-right seat empty.
static bool scene_counter_3p(void)
{
    game_begin(3);
    counter_adjust(SEAT_P3, 21, render_now());
    counter_adjust(SEAT_P2, 5, render_now());
    counter_adjust(SEAT_P1, 16, render_now());
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(60, 60, 2);   // Osha (far left, turned) plus half is the screen's right: +2
    taps(360, 80, 1);  // the empty far-right seat: not a counting target
    check(counter_game()->damage[SEAT_P3] == 23, "3P P3 damage 23");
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
    touch_down(240 + 20, 150 + 14);   // the near right half of the hub: Kylo Ren (near-right) opens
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
    touch_tap(220, 145, 100);    // the hub's top edge, left half: still Rey (near-left), upright
    return render_save("hint-hub") && !s_failed;
}

static bool scene_hint_name(void)
{
    game_begin(4);
    ui_up();
    touch_tap(120, 142, 100);   // Osha's name (far left, turned)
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

// 4P with 18 history entries: damage Osha 12, Darth Sidious 7, Rey 18, Kylo Ren 4.
static void ring_board_4p(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    int step = 0;
    history_changes(SEAT_P3, 6, 2, &step);
    history_changes(SEAT_P4, 3, 2, &step);
    history_changes(SEAT_P4, 1, 1, &step);   // 7 in four changes
    history_changes(SEAT_P1, 6, 3, &step);
    history_changes(SEAT_P2, 2, 2, &step);
    timer_running_at_41_08();
    ui_up();
    render_jump(TIMER_41_08_JUMP_MS - 300);   // the hold takes about 0.5 s: the ring opens on 41:08
}

static const lv_point_t HUB_NEAR_4P = { 260, 164 };   // Kylo Ren, near right

static void open_ring_at(lv_point_t p)
{
    // The indev reads every ~40 ms here, so a hold must last a bit over UI_HOLD_MS.
    touch_hold(p.x, p.y, 600, 50);
}

// A hub hold always faces the near seats (SPEC section 6), so nothing on the
// board opens a far ring today; the far ring is kept behind ui_open_ring and
// these scenes open it directly.
static void open_ring_for(uint8_t seat)
{
    ui_open_ring(seat);
    render_advance(100);
}

// The state of the design 06: the 4P board dimmed, opened by a near seat, History pressed.
static bool scene_ring_menu(void)
{
    ring_board_4p();
    open_ring_at(HUB_NEAR_4P);
    check(counter_game()->damage[SEAT_P1] == 18 && slate_history_count(counter_history()) == 18, "ring board state");
    touch_down(240, 47);   // History
    render_advance(100);
    return render_save("06-ring-menu") && !s_failed;
}

// A far seat opens it: the ring is turned 180. Settings (at the top then) is held.
static bool scene_ring_far(void)
{
    ring_board_4p();
    open_ring_for(SEAT_P3);
    touch_tap(240, 270, 100);   // the ring's History sector is at the bottom now: opens the History placeholder card (the ring closes)
    check(ui_card_is_open(), "the card is open");
    check(ui_back() && !ui_card_is_open(), "back closes the card");
    check(ui_back(), "back was on the ring menu");
    check(!ui_back(), "back is on the board, nothing left");
    open_ring_for(SEAT_P3);
    touch_down(240, 275);   // the far ring's History, at the bottom
    render_advance(100);
    return render_save("ring-far") && !s_failed;
}

static bool scene_ring_2p(void)
{
    game_begin(2);
    counter_adjust(SEAT_FAR_2P, 9, render_now());
    counter_adjust(SEAT_NEAR_2P, 12, render_now() + 20000u);
    timer_running_at_41_08();
    ui_up();
    render_jump(TIMER_41_08_JUMP_MS - 300);
    open_ring_for(SEAT_FAR_2P);   // the far seat (turned)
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
    // The header's back goes to the ring too; Done on the player card does not.
    open_ring_at(HUB_NEAR_4P);
    touch_tap(330, 100, 100);   // Timer
    check(ui_card_is_open(), "the timer card opened");
    touch_tap(30, 34, 100);     // the header's back
    check(!ui_card_is_open(), "the header's back closed the card");
    check(ui_back() && !ui_back(), "the header's back went to the ring");
    open_ring_at(HUB_NEAR_4P);
    touch_tap(150, 210, 100);   // Players
    check(ui_card_is_open(), "the player card opened");
    touch_tap(440, 34, 100);    // Done
    check(!ui_card_is_open() && !ui_back(), "Done went to the board");
    // A card opened by holding a name (no ring) goes back to the board.
    ui_open_player_card(SEAT_P1);
    check(ui_back() && !ui_back(), "back from a name's card is the board");
    return ok && !s_failed;
}

// ---- Two fingers ----
//
// Finger 1 is the second touch device (the board reads two fingers by id). No
// design reference: these scenes are checks, and their PNGs are for a look.

static void taps2(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    touch_finger_down(0, x0, y0);
    touch_finger_down(1, x1, y1);
    render_advance(60);
    touch_finger_up(0);
    touch_finger_up(1);
    render_advance(150);
}

static void tap_finger(int finger, int32_t x, int32_t y)
{
    touch_finger_down(finger, x, y);
    render_advance(60);
    touch_finger_up(finger);
    render_advance(100);
}

// 4P board, every seat at 10. The plus halves are: near seats the right, far
// seats the left of their panel (the 4P taps above).
#define P1_PLUS   200, 260
#define P1_PLUS_B 180, 300
#define P1_MINUS  40, 260
#define P2_PLUS   440, 260
#define P4_PLUS   290, 100

static void board_4p_at_10(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    for (uint8_t i = 0; i < 4; i++) {
        counter_adjust(i, 10, render_now());
    }
    ui_up();
    render_advance(300);
}

static bool damage_of(const uint8_t *d, int p1, int p2, int p3, int p4)
{
    return d[SEAT_P1] == p1 && d[SEAT_P2] == p2 && d[SEAT_P3] == p3 && d[SEAT_P4] == p4;
}

// Both taps at the same moment count; so do overlapping and staggered ones, a
// hold on one finger while the other taps, and two fingers on one panel.
static bool scene_multitouch_counting(void)
{
    board_4p_at_10();
    const uint8_t *d = counter_game()->damage;

    taps2(P1_PLUS, P4_PLUS);   // down in the same read
    check(damage_of(d, 11, 10, 10, 11), "both taps at once count");

    touch_finger_down(0, P1_PLUS);   // staggered: 0 down, 1 down, 0 up, 1 up
    render_advance(40);
    touch_finger_down(1, P2_PLUS);
    render_advance(40);
    touch_finger_up(0);
    render_advance(40);
    touch_finger_up(1);
    render_advance(200);
    check(damage_of(d, 12, 11, 10, 11), "staggered overlapping taps count");

    for (int i = 0; i < 5; i++) {   // quick taps by both, again and again
        taps2(P1_PLUS, P2_PLUS);
    }
    check(damage_of(d, 17, 16, 10, 11), "5 + 5 quick taps by two fingers");

    // Finger 0 holds (+5 once), finger 1 taps another panel meanwhile.
    touch_finger_down(0, P1_PLUS);
    render_advance(100);
    for (int i = 0; i < 3; i++) {
        tap_finger(1, P2_PLUS);
    }
    render_advance(300);   // 700 ms down
    check(damage_of(d, 22, 19, 10, 11), "hold +5 on one finger, 3 taps by the other");
    const bool ok = render_save("multitouch-counting");
    render_advance(1000);
    touch_finger_up(0);
    render_advance(200);
    check(damage_of(d, 22, 19, 10, 11), "no repeat, nothing on release");

    taps2(P1_PLUS, P1_PLUS_B);   // two fingers on one panel
    check(damage_of(d, 24, 19, 10, 11), "two fingers on one panel: +2");

    touch_finger_down(0, P1_PLUS);   // one holds, the other taps the same panel's minus half
    render_advance(100);
    tap_finger(1, P1_MINUS);
    render_advance(400);
    touch_finger_up(0);
    render_advance(200);
    check(damage_of(d, 28, 19, 10, 11), "hold +5 and a minus tap on one panel");

    tap_finger(0, P1_PLUS);   // nothing stuck: a single finger still counts
    tap_finger(1, P4_PLUS);
    check(damage_of(d, 29, 19, 10, 12), "single fingers still count");
    return ok && !s_failed;
}

// The ring opened by one finger's hold stays open when the other finger lifts,
// and only the finger that pressed a sector can trigger it.
static bool scene_multitouch_ring(void)
{
    ring_board_4p();
    touch_finger_down(0, 260, 164);   // hold the hub; finger 0 stays down
    render_advance(600);
    check(ui_ring_is_open(), "the hold opened the ring");

    touch_finger_down(1, 330, 100);   // Timer
    render_advance(100);
    const bool ok = render_save("multitouch-ring");
    touch_finger_move(0, 330, 100);   // finger 0 slides onto the same sector and lifts there
    render_advance(60);
    touch_finger_up(0);
    render_advance(100);
    check(ui_ring_is_open() && !ui_card_is_open(), "finger 0's release did not trigger the sector");
    touch_finger_up(1);
    render_advance(100);
    check(ui_card_is_open(), "finger 1's release opened the Timer card");
    check(ui_back() && !ui_card_is_open() && ui_ring_is_open(), "back goes to the ring");

    // Finger 1 holds Players; finger 0 taps the center, which would close the ring.
    touch_finger_down(1, 150, 210);
    render_advance(100);
    tap_finger(0, 240, 160);
    check(ui_ring_is_open() && !ui_card_is_open(), "the other finger's center tap did not close the ring");
    touch_finger_up(1);
    render_advance(100);
    check(ui_card_is_open(), "finger 1 opened the Players card");
    check(ui_back() && ui_back() && !ui_back(), "back to the board");

    // A finger that is down outside when the other one lifts: still open.
    open_ring_at(HUB_NEAR_4P);
    touch_finger_down(0, 20, 20);   // outside the ring: closes on release
    render_advance(60);
    touch_finger_down(1, 330, 100);
    render_advance(60);
    touch_finger_up(1);   // finger 1 pressed second: refused, nothing happens
    render_advance(100);
    check(ui_ring_is_open(), "the second finger's release changed nothing");
    touch_finger_up(0);
    render_advance(100);
    check(!ui_ring_is_open(), "the first finger's release outside closed it");
    return ok && !s_failed;
}

// Presses in progress when things open, close or are rebuilt.
static bool scene_multitouch_objects(void)
{
    board_4p_at_10();
    const uint8_t *d = counter_game()->damage;

    // Both fingers on the hub: the second one's release does not cancel the hold.
    const slate_rect_t hub = ui_board_layout()->hub;
    touch_finger_down(0, hub.x + hub.w / 4, hub.y + hub.h / 2);
    render_advance(200);
    touch_finger_down(1, hub.x + hub.w * 3 / 4, hub.y + hub.h / 2);
    render_advance(60);
    touch_finger_up(1);
    render_advance(400);
    check(ui_ring_is_open(), "the hub hold ran on after the other finger came and went");
    touch_finger_up(0);
    render_advance(100);
    check(ui_ring_is_open() && ui_back() && !ui_ring_is_open(), "ring closes");

    // A panel press is in progress when the ring opens: dropped, nothing stuck.
    touch_finger_down(0, hub.x + hub.w / 2, hub.y + hub.h / 2);
    render_advance(300);
    touch_finger_down(1, P1_PLUS);   // the ring opens 150 ms later, before this press is a hold
    render_advance(400);
    check(ui_ring_is_open(), "ring opened with a panel pressed");
    touch_finger_up(1);
    render_advance(100);
    check(ui_ring_is_open(), "the panel finger's release did not close it");
    touch_finger_up(0);
    render_advance(100);
    check(ui_back() && !ui_ring_is_open(), "ring closes");
    check(damage_of(d, 10, 10, 10, 10), "the dropped press counted nothing");
    tap_finger(1, P1_PLUS);
    tap_finger(0, P4_PLUS);
    check(damage_of(d, 11, 10, 10, 11), "the board counts again");

    // Both names held at once: one card opens, nothing else happens.
    touch_finger_down(0, 120, 142);   // Osha
    touch_finger_down(1, 360, 142);   // Darth Sidious
    render_advance(700);
    check(ui_card_is_open(), "a name hold opened a card");
    touch_finger_up(0);
    touch_finger_up(1);
    render_advance(200);
    check(ui_back() && !ui_card_is_open() && !ui_back(), "back to the board");

    // A card is popped under a finger that presses on it.
    ui_open_card(UI_CARD_TIMER, SEAT_P2);
    render_advance(100);
    touch_finger_down(1, 240, 200);
    render_advance(100);
    check(ui_back() && !ui_card_is_open(), "card popped");
    touch_finger_down(0, P1_PLUS);
    render_advance(100);
    touch_finger_up(1);
    touch_finger_up(0);
    render_advance(200);
    tap_finger(0, P1_PLUS);

    // The board is rebuilt under two presses (game setup start).
    touch_finger_down(0, P1_PLUS);
    touch_finger_down(1, P4_PLUS);
    render_advance(100);
    counter_new_game(2, render_now());
    ui_rebuild();
    render_advance(300);
    touch_finger_up(0);
    touch_finger_up(1);
    render_advance(300);
    const uint8_t before = counter_game()->damage[0];
    tap_finger(1, 260, 380);   // the 2P board (portrait): near seat, plus half
    check(counter_game()->damage[0] == before + 1, "the new board counts");
    return render_save("multitouch-objects") && !s_failed;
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
    card_at(UI_CARD_RESET, SEAT_NEAR_4P);
    return render_save("08-reset-card") && !s_failed;
}

// The Reset card's timer line: kept running, kept paused, and none with the timer off.
static bool reset_card_timer_states(uint8_t players, uint8_t seat, const char *prefix)
{
    char name[48];
    timer_41_08_board(players);
    card_at(UI_CARD_RESET, seat);
    snprintf(name, sizeof(name), "%s-running", prefix);
    bool ok = render_save(name);
    check(ui_back(), "back");
    counter_timer_toggle(render_now());           // pause
    card_at(UI_CARD_RESET, seat);
    snprintf(name, sizeof(name), "%s-paused", prefix);
    ok = render_save(name) && ok;
    check(ui_back(), "back");
    counter_set_timer_enabled(false, render_now());
    card_at(UI_CARD_RESET, seat);
    snprintf(name, sizeof(name), "%s-timer-off", prefix);
    return render_save(name) && ok && !s_failed;
}

static bool scene_reset_card_timer_landscape(void)
{
    return reset_card_timer_states(4, SEAT_NEAR_4P, "reset-card");
}

static bool scene_reset_card_timer_portrait(void)
{
    return reset_card_timer_states(2, SEAT_NEAR_2P, "reset-card-portrait");
}

// Reset game with the timer paused or in overtime: the timer stays as it was.
static bool scene_reset_keeps_timer_states(void)
{
    timer_41_08_board(2);
    counter_adjust(0, 5, render_now());
    counter_timer_toggle(render_now());           // paused at 41:08 (or so)
    const int32_t paused_remaining = slate_timer_remaining_ms(counter_timer(), render_now());
    counter_reset_game(render_now());
    render_advance(3000);
    check(!slate_timer_running(counter_timer()), "stays paused");
    check(slate_timer_remaining_ms(counter_timer(), render_now()) == paused_remaining, "paused time kept");
    check(counter_game()->damage[0] == 0, "damage cleared");
    counter_timer_toggle(render_now());           // run on into overtime
    render_jump(55 * 60 * 1000 + 120 * 1000);
    check(slate_timer_remaining_ms(counter_timer(), render_now()) < 0, "overtime");
    counter_reset_game(render_now());
    check(slate_timer_running(counter_timer()) && slate_timer_remaining_ms(counter_timer(), render_now()) < 0,
          "overtime goes on");
    return !s_failed;
}

static bool scene_reset_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_RESET, SEAT_NEAR_2P);
    return render_save("reset-portrait") && !s_failed;
}

static bool scene_game_setup(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_4P);
    return render_save("09-game-setup") && !s_failed;
}

static bool scene_game_setup_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_2P);
    return render_save("10-game-setup-portrait") && !s_failed;
}

// The 3P tile is selected: the 4P board with the near-left seat empty.
static bool scene_game_setup_3p(void)
{
    game_begin(3);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_4P);
    return render_save("game-setup-3p") && !s_failed;
}

static bool scene_timer_card(void)
{
    timer_41_08_board(4);
    card_at(UI_CARD_TIMER, SEAT_NEAR_4P);
    return render_save("12-timer-card") && !s_failed;
}

static bool scene_timer_portrait(void)
{
    timer_41_08_board(2);
    card_at(UI_CARD_TIMER, SEAT_NEAR_2P);
    return render_save("timer-portrait") && !s_failed;
}

// Past the end: +03:12 in OVERTIME. The card ticks the time label by itself.
static bool scene_timer_overtime(void)
{
    game_begin(4);
    timer_running_at_41_08();
    ui_up();
    card_at(UI_CARD_TIMER, SEAT_NEAR_4P);
    render_jump(55 * 60 * 1000 + (3 * 60 + 12) * 1000 + 300);   // the card's tick runs at the jump
    render_advance(100);
    return render_save("timer-overtime") && !s_failed;
}

static bool scene_settings_card(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_4P);
    return render_save("14-settings-card") && !s_failed;
}

static bool scene_settings_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_2P);
    return render_save("settings-portrait") && !s_failed;
}

// A card opened by a far seat (Osha, 180 degrees) through the far ring: its
// Timer sector, then back to the board with the board's rotation.
static bool scene_card_far(void)
{
    timer_41_08_board(4);
    open_ring_for(SEAT_P3);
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

// 2P: the far seat (top) gets portrait 180, the near seat (bottom) portrait 0.
static bool scene_card_facing_2p(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_FAR_2P);
    check(lv_display_get_rotation(NULL) == LV_DISPLAY_ROTATION_180, "far seat: portrait 180");
    check(lv_display_get_horizontal_resolution(NULL) == 320, "portrait card");
    bool ok = render_save("card-far-2p");
    check(ui_back(), "back");
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_2P);
    check(lv_display_get_rotation(NULL) == LV_DISPLAY_ROTATION_0, "near seat: portrait 0");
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

// ---- Charging mode (the board was off, USB powered it on): no counter, no UI ----

// What the startup has: landscape display, the rotation callback, no
// brightness hook, no counter, no UI.
static void charging_startup(void)
{
    render_begin();
    render_set_landscape(true);
    ui_set_rotate_fn(rotate, BOARD_LANDSCAPE_ROTATION);
}

static bool scene_charged(void)
{
    charging_startup();
    ui_set_brightness_fn(brightness_hook);   // the startup dims by hand; here the hook shows the level
    ui_charging_show(100, false);
    render_advance(1100);   // past the first blink: nothing blinks
    check(s_brightness == UI_CHARGING_BRIGHTNESS, "dimmed");
    const bool ok = render_save("charging-charged");
    ui_charging_hide();
    return ok && !s_failed;
}

static bool scene_plugged_in(void)
{
    charging_startup();
    ui_charging_show(62, false);
    render_advance(1100);   // the blink would have lit the fourth segment by now
    bool ok = render_save("charging-plugged-in");
    ui_charging_show(62, true);   // an update to charging: the word and the blink come back
    render_advance(1000);
    ok = ok && render_save("charging-plugged-in-then-charging");
    ui_charging_hide();
    return ok && !s_failed;
}

// Charging mode, then PWR: the charging screen goes, the normal start follows
// as after power-on. Nothing is left behind, the rotation and brightness are right.
static bool scene_charging_then_start(void)
{
    charging_startup();
    const uint32_t screens_before = lv_display_get_default()->screen_cnt;
    ui_charging_show(62, true);   // no hook yet: the backlight is not touched
    render_advance(100);
    check(s_brightness == -1, "no brightness change before the first frame");
    check(lv_display_get_rotation(NULL) == BOARD_LANDSCAPE_ROTATION, "charging: landscape");
    bool ok = render_save("charging-before-start");
    ui_charging_hide();
    check(s_brightness == -1, "no brightness restored without a UI");
    check(lv_display_get_rotation(NULL) == BOARD_LANDSCAPE_ROTATION, "back: landscape");
    check(lv_display_get_default()->screen_cnt == screens_before, "the charging screen is deleted");
    check(lv_obj_get_child_count(lv_screen_active()) == 0, "the first screen is empty");
    ui_boot_show();   // the normal start
    render_advance(100);
    ok = ok && render_save("charging-boot-after");
    ui_set_brightness_fn(brightness_hook);
    counter_init();
    ui_start(render_indevs(), rotate);
    render_advance(1100);
    check(s_brightness == counter_settings()->brightness, "the saved brightness");
    check(lv_display_get_default()->screen_cnt == screens_before + 0 || lv_display_get_default()->screen_cnt == screens_before,
          "one screen: the counter");
    check(lv_display_get_rotation(NULL) == BOARD_LANDSCAPE_ROTATION, "counter: landscape");
    check(!ui_back(), "nothing open: no overlay left");
    ok = ok && render_save("charging-then-start");
    return ok && !s_failed;
}

// Hold the hub, Reset, Reset game: the board shows zeros again.
static bool scene_reset_e2e(void)
{
    ring_board_4p();
    open_ring_at(HUB_NEAR_4P);
    touch_tap(154, 100, 150);   // Reset, upper left of the ring
    check(ui_card_is_open(), "reset card open");
    const int32_t before = slate_timer_remaining_ms(counter_timer(), render_now());
    touch_tap(320, 280, 200);   // Reset game
    check(!ui_card_is_open(), "back on the board");
    check(counter_game()->damage[0] == 0 && counter_game()->damage[SEAT_P1] == 0, "damage cleared");
    check(slate_history_count(counter_history()) == 0, "history cleared");
    // The timer is not touched: still running, and the remaining time only went down by the real time that passed.
    const int32_t after = slate_timer_remaining_ms(counter_timer(), render_now());
    check(slate_timer_running(counter_timer()), "timer still running");
    check(before > 0 && after <= before && before - after < 2000, "remaining time kept");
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
    check(!ui_card_is_open() && counter_game()->damage[SEAT_P1] == 18, "cancel keeps the game");
    open_ring_at(HUB_NEAR_4P);
    touch_tap(154, 100, 150);
    touch_tap(30, 33, 200);    // the back button
    check(!ui_card_is_open() && counter_game()->damage[SEAT_P1] == 18, "back keeps the game");
    return render_save("reset-cancel") && !s_failed;
}

// Game setup: pick 2 players and bottom / top counting, Start.
static bool scene_setup_start(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_4P);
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
    card_at(UI_CARD_TIMER, SEAT_NEAR_4P);
    touch_tap(124, 235, 200);   // Pause
    check(!slate_timer_running(counter_timer()), "paused");
    touch_tap(432, 118, 200);   // +5
    check(counter_settings()->timer_minutes == 60, "60 min");
    touch_tap(268, 118, 200);   // -5
    touch_tap(268, 118, 200);
    check(counter_settings()->timer_minutes == 50, "50 min");
    touch_tap(410, 235, 200);   // Timer off
    check(!counter_settings()->timer_enabled, "timer off");
    bool ok = render_save("timer-off");
    touch_tap(410, 235, 200);   // Timer on
    check(counter_settings()->timer_enabled, "timer on");
    return ok && !s_failed;
}

// Settings: brightness, auto-off to Off, battery.
static bool scene_settings_edit(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_4P);
    touch_tap(204, 111, 150);   // brightness +
    check(counter_settings()->brightness == 70 && s_brightness == 70, "brightness 70, live");
    check(counter_settings()->auto_off_enabled && counter_settings()->auto_off_minutes == 15, "auto-off 15 by default");
    for (int i = 0; i < 2; i++) {
        touch_tap(276, 111, 150);   // auto-off -: 5, Off
    }
    check(!counter_settings()->auto_off_enabled, "auto-off off");
    bool shown_off = render_save("settings-auto-off-off");
    touch_tap(276, 111, 150);   // auto-off - from Off rolls over to 90
    check(counter_settings()->auto_off_enabled && counter_settings()->auto_off_minutes == 90, "auto-off 90");
    shown_off = render_save("settings-auto-off-90") && shown_off;
    touch_tap(438, 111, 150);   // auto-off + at 90: Off
    check(!counter_settings()->auto_off_enabled, "auto-off off again");
    touch_tap(438, 111, 150);   // auto-off + at Off: 5 min
    check(counter_settings()->auto_off_enabled && counter_settings()->auto_off_minutes == 5, "auto-off 5");
    check(shown_off, "saved");
    touch_tap(124, 187, 150);   // battery: Icon
    check(counter_settings()->battery_display == SLATE_BATTERY_DISPLAY_ICON, "battery icon");
    return render_save("settings-edit") && !s_failed;
}

// ---- History, player card, keyboard and custom color ----

// One history entry at a game time (the timer started at the scene's start).
static void change_at(uint8_t player, int16_t delta, unsigned minutes, unsigned seconds, uint32_t start_ms)
{
    counter_adjust(player, delta, start_ms + (minutes * 60u + seconds) * 1000u);
}

// 4P, 18 changes, newest last: the 7 newest are the design's rows (card 13).
static void history_18(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    const uint32_t t0 = render_now();
    timer_running_at_41_08();
    // Older changes, net zero for P4 and for the P3 pair.
    change_at(SEAT_P2, 2, 0, 50, t0);
    change_at(SEAT_P3, 5, 2, 15, t0);
    change_at(SEAT_P1, 6, 3, 40, t0);
    change_at(SEAT_P2, -1, 5, 5, t0);
    change_at(SEAT_P3, 4, 7, 20, t0);
    change_at(SEAT_P1, 5, 8, 44, t0);
    change_at(SEAT_P2, 2, 10, 30, t0);
    change_at(SEAT_P4, 2, 11, 0, t0);
    change_at(SEAT_P4, -2, 12, 30, t0);
    change_at(SEAT_P3, 2, 14, 0, t0);
    change_at(SEAT_P3, -2, 16, 10, t0);
    // The design's rows, oldest first.
    change_at(SEAT_P4, 4, 18, 12, t0);
    change_at(SEAT_P1, 2, 19, 47, t0);
    change_at(SEAT_P3, 4, 22, 3, t0);
    change_at(SEAT_P3, -1, 23, 41, t0);
    change_at(SEAT_P2, 1, 25, 14, t0);
    change_at(SEAT_P1, 5, 26, 30, t0);
    change_at(SEAT_P4, 3, 27, 52, t0);
}

static bool scene_history_card(void)
{
    history_18();
    ui_up();
    check(slate_history_count(counter_history()) == 18, "18 changes");
    card_at(UI_CARD_HISTORY, SEAT_NEAR_4P);
    return render_save("13-history-card") && !s_failed;
}

static bool scene_history_portrait(void)
{
    game_begin(2);
    const uint32_t t0 = render_now();
    timer_running_at_41_08();
    for (int i = 0; i < 14; i++) {
        change_at((uint8_t)(i % 2), (int16_t)(i % 3 == 0 ? -1 : 2 + i % 4), (unsigned)(i * 2), (unsigned)(i * 7 % 60), t0);
    }
    ui_up();
    card_at(UI_CARD_HISTORY, SEAT_NEAR_2P);
    return render_save("history-portrait") && !s_failed;
}

static bool scene_history_empty(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_HISTORY, SEAT_NEAR_4P);
    return render_save("history-empty") && !s_failed;
}

static double ms_since(const struct timespec *t0)
{
    struct timespec t1;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return (double)(t1.tv_sec - t0->tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0->tv_nsec) / 1e6;
}

// A full history (200 entries, the oldest dropped), opened and scrolled by touch.
static bool scene_history_scrolled(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    timer_running_at_41_08();
    for (int i = 0; i < 230; i++) {
        counter_adjust((uint8_t)(i % 4), (int16_t)(i % 3 == 0 ? -1 : 1 + i % 5), render_now() + (uint32_t)i * 20000u);
    }
    ui_up();
    check(slate_history_count(counter_history()) == 200, "200 entries");
    struct timespec t0;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    card_at(UI_CARD_HISTORY, SEAT_NEAR_4P);
    printf("history card with 200 entries: opened in %.2f ms (includes 100 ms of simulated time)\n", ms_since(&t0));
    // Drag up by 3 rows plus a bit: a slow drag, so no momentum to speak of.
    touch_down(240, 250);
    render_advance(40);
    for (int y = 250; y >= 100; y -= 10) {
        touch_move(240, y);
        render_advance(20);
    }
    touch_up();
    render_advance(1500);
    return render_save("history-scrolled") && !s_failed;
}

// Bix (P2) as in the design: yellow text, heroism then vigilance, name Bix.
static void bix_setup(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    edit_begin(&edit, 4);
    set_name(&edit, SEAT_P2, "Bix");
    set_icons(&edit, SEAT_P2, SLATE_ICON_HEROISM, SLATE_ICON_VIGILANCE, SLATE_ICON_NONE);
    set_color(&edit, SEAT_P2, SLATE_PRESET_YELLOW_TEXT);
    edit_commit(&edit);
    counter_adjust(SEAT_P2, 4, render_now());
    ui_up();
}

static bool scene_player_card(void)
{
    bix_setup();
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    return render_save("11-player-card") && !s_failed;
}

static bool scene_player_portrait(void)
{
    game_begin(2);
    edit_t edit;
    edit_begin(&edit, 2);
    set_color(&edit, SEAT_NEAR_2P, SLATE_PRESET_BLUE_BG);
    edit_commit(&edit);
    ui_up();
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_2P);
    return render_save("player-portrait") && !s_failed;
}

static bool scene_keyboard(void)
{
    bix_setup();
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    touch_tap(418, 92, 150);   // Edit name
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "keyboard") == 0, "keyboard open");
    return render_save("15-keyboard") && !s_failed;
}

static bool scene_keyboard_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_2P);
    touch_tap(250, 92, 150);   // Edit name
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "keyboard") == 0, "keyboard open");
    touch_tap(21, 90, 150);    // Q
    return render_save("keyboard-portrait") && !s_failed;
}

// The 123 page, with the name part typed.
static bool scene_keyboard_123(void)
{
    bix_setup();
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    touch_tap(418, 92, 150);
    touch_tap(56, 258, 150);   // 123
    touch_tap(124, 90, 150);   // 3
    return render_save("keyboard-123") && !s_failed;
}

// Teal background, yellow text (the design's card 16).
static bool scene_custom_color(void)
{
    bix_setup();
    edit_t edit;
    edit_begin(&edit, 4);
    edit.preset->players[SEAT_P2].bg = 0x108583;
    edit.preset->players[SEAT_P2].text = 0xE8C04A;
    edit_commit(&edit);
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    touch_tap(436, 236, 150);   // +
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "custom color") == 0, "custom color open");
    return render_save("16-custom-color") && !s_failed;
}

static bool scene_custom_color_portrait(void)
{
    game_begin(2);
    edit_t edit;
    edit_begin(&edit, 2);
    edit.preset->players[SEAT_NEAR_2P].bg = 0x108583;
    edit.preset->players[SEAT_NEAR_2P].text = 0xE8C04A;
    edit_commit(&edit);
    ui_up();
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_2P);
    touch_tap(284, 370, 150);   // + (the last circle, second row)
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "custom color") == 0, "custom color open");
    return render_save("custom-color-portrait") && !s_failed;
}

// Hold a name, Edit name, type "Zed", Done, Done: the board shows the new name.
static bool scene_player_name_e2e(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    ui_up();
    touch_hold(120, 142, 700, 250);   // Osha's name (far left, turned)
    check(ui_card_is_open() && strcmp(ui_card_top()->def->name, "player") == 0, "player card open");
    check(ui_card_top()->opener == SEAT_P3, "for Osha");
    touch_tap(418, 92, 150);    // Edit name
    touch_tap(101, 202, 120);   // Z (the first letter is a capital)
    touch_tap(124, 90, 120);    // e
    touch_tap(147, 146, 120);   // d
    touch_tap(440, 32, 250);    // Done (keyboard)
    check(strcmp(ui_card_top()->def->name, "player") == 0, "back on the player card");
    check(strcmp(counter_player(SEAT_P3)->name, "") == 0, "not saved yet");
    touch_tap(421, 32, 300);    // Done (player card)
    check(!ui_card_is_open(), "back on the board");
    check(strcmp(counter_player(SEAT_P3)->name, "Zed") == 0, "name Zed");
    return render_save("player-name-e2e") && !s_failed;
}

// Back from the keyboard throws the typing away; icon picks keep their order;
// a preset color; Done stores it all.
static bool scene_player_pick_e2e(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);   // Osha: cunning, heroism
    ui_up();
    card_at(UI_CARD_PLAYERS, SEAT_P3);
    touch_tap(418, 92, 150);    // Edit name
    touch_tap(124, 90, 120);    // E
    touch_tap(30, 32, 250);     // back: cancel
    check(strcmp(ui_card_top()->def->name, "player") == 0, "player card after back");
    touch_tap(132, 177, 150);   // Command (2nd tile): third pick
    touch_tap(436, 177, 150);   // Heroism (6th tile): off, the rest shift forward
    bool ok = render_save("player-picks");
    touch_tap(81, 236, 150);    // Blue background
    touch_tap(421, 32, 300);    // Done
    check(!ui_card_is_open(), "back on the board");
    const slate_player_t *p = counter_player(SEAT_P3);
    check(p->icons[0] == SLATE_ICON_CUNNING && p->icons[1] == SLATE_ICON_COMMAND && p->icons[2] == SLATE_ICON_NONE,
          "icons cunning, command");
    check(p->bg == SLATE_COLOR_PRESETS[SLATE_PRESET_BLUE_BG].background, "blue background");
    check(strcmp(p->name, "") == 0, "name unchanged");
    return render_save("player-pick-e2e") && ok && !s_failed;
}

// Custom color: Use sets both colors on the card, Done stores them.
static bool scene_custom_color_e2e(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_4P);
    touch_tap(436, 236, 150);   // +
    touch_tap(290, 194, 150);   // swatch: mid teal (row 2, column 6) as the background
    touch_tap(360, 88, 150);    // Text toggle
    touch_tap(444, 140, 150);   // light yellow? (row 1, col 8 is pink deep); any swatch
    touch_tap(436, 32, 250);    // Use
    check(strcmp(ui_card_top()->def->name, "player") == 0, "back on the player card");
    bool ok = render_save("custom-color-used");
    touch_tap(421, 32, 300);    // Done
    check(!ui_card_is_open(), "back on the board");
    check(counter_player(SEAT_NEAR_4P)->bg == SLATE_COLOR_SWATCHES[SLATE_COLOR_SWATCH_COLS * 1 + 5], "mid teal background");
    check(slate_color_find_preset(counter_player(SEAT_NEAR_4P)->bg, counter_player(SEAT_NEAR_4P)->text) < 0, "a custom pair");
    return render_save("custom-color-board") && ok && !s_failed;
}

// ---- Persistence: change things, power cycle, check what came back ----

// Let the save policy run (2 s idle, the UI's 1 s tick polls it).
#define SAVE_SETTLE_MS 3500

// What a power cycle does: the UI and LVGL go away, RAM state is lost, storage
// stays, then the app starts again the way main.c does (counter_init, ui_start).
static void power_cycle(void)
{
    render_power_cycle();
    s_brightness = -1;   // nothing applied yet
    counter_init();
    ui_up();
}

// Two settings structs are the same if their saved forms are.
static bool same_settings(const slate_settings_t *a, const slate_settings_t *b)
{
    uint8_t x[SLATE_SETTINGS_ENCODED_MAX], y[SLATE_SETTINGS_ENCODED_MAX];
    const size_t nx = slate_settings_encode(a, x, sizeof(x));
    const size_t ny = slate_settings_encode(b, y, sizeof(y));
    return nx > 0 && nx == ny && memcmp(x, y, nx) == 0;
}

static bool settings_are_defaults(void)
{
    slate_settings_t defaults;
    slate_settings_defaults(&defaults);
    return same_settings(counter_settings(), &defaults);
}

static bool damage_is(const uint8_t a, const uint8_t b, const uint8_t c, const uint8_t d)
{
    const slate_game_t *g = counter_game();
    return g->damage[0] == a && g->damage[1] == b && g->damage[2] == c && g->damage[3] == d;
}

static bool scene_persist_settings(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_4P);
    touch_tap(204, 111, 150);   // brightness +
    touch_tap(124, 187, 150);   // battery: Icon
    check(!host_storage_has("settings"), "not written before the idle delay");
    render_advance(SAVE_SETTLE_MS);
    check(host_storage_has("settings"), "written after the idle delay");
    const slate_settings_t before = *counter_settings();
    check(before.brightness == 70 && before.battery_display == SLATE_BATTERY_DISPLAY_ICON, "changed");
    power_cycle();
    check(same_settings(counter_settings(), &before), "settings survive");
    check(s_brightness == 70, "brightness applied at start");
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_4P);
    return render_save("persist-settings") && !s_failed;
}

static bool scene_persist_player(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    ui_up();
    // Rename P1, new icons and a preset color for P2, a custom pair for P3, through the real call.
    slate_player_t p = *counter_player(0);
    snprintf(p.name, sizeof(p.name), "Zed");
    check(counter_set_player(0, &p, render_now()), "P1 stored");
    p = *counter_player(1);
    p.icons[0] = SLATE_ICON_CUNNING;
    p.icons[1] = SLATE_ICON_AGGRESSION;
    p.icons[2] = SLATE_ICON_NONE;
    p.bg = SLATE_COLOR_PRESETS[SLATE_PRESET_BLUE_BG].background;
    p.text = SLATE_COLOR_PRESETS[SLATE_PRESET_BLUE_BG].text;
    check(counter_set_player(1, &p, render_now()), "P2 stored");
    p = *counter_player(2);
    p.bg = SLATE_COLOR_SWATCHES[SLATE_COLOR_SWATCH_COLS * 1 + 5];
    check(counter_set_player(2, &p, render_now()), "P3 stored");
    const slate_player_t want[3] = { *counter_player(0), *counter_player(1), *counter_player(2) };
    check(counter_set_player(3, &want[0], render_now()), "P4 stored");   // same profile twice is fine
    p = *counter_player(3);
    snprintf(p.name, sizeof(p.name), "%s", "Mia");
    counter_set_player(3, &p, render_now());
    render_advance(SAVE_SETTLE_MS);
    power_cycle();
    check(counter_game()->player_count == 4, "4 players");
    check(strcmp(counter_player(0)->name, "Zed") == 0, "P1 name");
    check(counter_player(1)->icons[0] == SLATE_ICON_CUNNING && counter_player(1)->icons[1] == SLATE_ICON_AGGRESSION &&
              counter_player(1)->icons[2] == SLATE_ICON_NONE, "P2 icons");
    check(counter_player(1)->bg == want[1].bg && counter_player(1)->text == want[1].text, "P2 colors");
    check(counter_player(2)->bg == want[2].bg && counter_player(2)->text == want[2].text, "P3 custom colors");
    check(strcmp(counter_player(3)->name, "Mia") == 0, "P4 name");
    // Other player counts keep their own presets.
    slate_settings_t defaults;
    slate_settings_defaults(&defaults);
    check(strcmp(slate_settings_preset(&defaults, 2)->players[0].name,
                 counter_settings()->presets[1].players[0].name) == 0, "the 2P preset is untouched");
    return render_save("persist-player") && !s_failed;
}

static bool scene_persist_game(void)
{
    game_begin(4);
    ui_up();
    counter_timer_toggle(render_now());
    counter_adjust(0, 5, render_now());
    render_advance(2000);
    counter_adjust(1, 3, render_now());
    counter_adjust(1, 4, render_now());
    render_advance(2000);
    counter_adjust(3, 12, render_now());
    check(counter_history()->count == 3, "history has three entries (two changes combine)");
    render_advance(SAVE_SETTLE_MS);
    // The timer keeps running: one re-save every 30 s.
    render_jump(31000);
    const uint32_t elapsed_before = slate_timer_elapsed_ms(counter_timer(), render_now());
    power_cycle();
    check(damage_is(5, 7, 0, 12), "damage survives");
    check(counter_history()->count == 3, "history survives");
    const slate_history_entry_t *newest = slate_history_get(counter_history(), 0);
    check(newest && newest->player == 3 && newest->delta == 12 && newest->total == 12, "newest entry");
    check(!slate_timer_running(counter_timer()), "timer comes back paused");
    const uint32_t elapsed = slate_timer_elapsed_ms(counter_timer(), render_now());
    check(elapsed + 3000 > elapsed_before && elapsed <= elapsed_before, "timer elapsed within a few seconds");
    // Playing on works.
    check(counter_adjust(0, 1, render_now()) == 1 && damage_is(6, 7, 0, 12), "can keep counting");
    return render_save("persist-game") && !s_failed;
}

static bool scene_persist_reset(void)
{
    game_begin(4);
    edit_t edit;
    four_player_setup(&edit);
    ui_up();
    slate_player_t p = *counter_player(1);
    snprintf(p.name, sizeof(p.name), "Kit");
    counter_set_player(1, &p, render_now());
    counter_timer_toggle(render_now());
    counter_adjust(1, 9, render_now());
    counter_adjust(2, 4, render_now());
    render_advance(SAVE_SETTLE_MS);
    slate_settings_t settings = *counter_settings();
    settings.brightness = 80;
    counter_set_settings(&settings, render_now());
    render_advance(SAVE_SETTLE_MS);
    check(damage_is(0, 9, 4, 0), "damage before reset");
    counter_reset_game(render_now());
    const uint32_t elapsed_at_reset = slate_timer_elapsed_ms(counter_timer(), render_now());
    check(slate_timer_running(counter_timer()) && elapsed_at_reset > 0, "the reset left the timer running");
    render_advance(SAVE_SETTLE_MS);
    const slate_settings_t kept = *counter_settings();
    power_cycle();
    check(damage_is(0, 0, 0, 0), "damage is 0");
    check(counter_history()->count == 0, "history is empty");
    // The saved timer came with the zeros: it was running at the reset, so it comes back paused
    // with the time it had at the reset plus what ran until the save (not idle at 0).
    const uint32_t elapsed_back = slate_timer_elapsed_ms(counter_timer(), render_now());
    check(!slate_timer_running(counter_timer()) && elapsed_back >= elapsed_at_reset &&
          elapsed_back <= elapsed_at_reset + SAVE_SETTLE_MS + 1000, "timer comes back paused, kept");
    check(same_settings(counter_settings(), &kept), "settings kept");
    check(counter_settings()->brightness == 80, "brightness kept");
    check(strcmp(counter_player(1)->name, "Kit") == 0, "names kept");
    check(counter_player(SEAT_P1)->icons[0] == SLATE_ICON_VIGILANCE, "icons kept");
    return render_save("persist-reset") && !s_failed;
}

// A saved 2P game for the corruption cases.
static void saved_2p_game(void)
{
    game_begin(2);
    ui_up();
    slate_player_t p = *counter_player(0);
    snprintf(p.name, sizeof(p.name), "Ana");
    counter_set_player(0, &p, render_now());
    counter_adjust(0, 6, render_now());
    counter_adjust(1, 2, render_now());
    counter_timer_toggle(render_now());
    render_advance(SAVE_SETTLE_MS);
    counter_timer_toggle(render_now());
    render_advance(SAVE_SETTLE_MS);
}

static bool scene_persist_corrupt(void)
{
    // Nothing saved at all: the defaults.
    render_begin();
    counter_init();
    ui_up();
    check(settings_are_defaults() && counter_game()->player_count == 1 && damage_is(0, 0, 0, 0), "empty storage");

    // A damaged history: the game stays, the history is empty.
    saved_2p_game();
    host_storage_corrupt("history", HOST_CORRUPT_FLIP);
    power_cycle();
    check(counter_game()->player_count == 2 && damage_is(6, 2, 0, 0), "game kept, history flipped");
    check(counter_history()->count == 0, "history empty");
    check(strcmp(counter_player(0)->name, "Ana") == 0, "settings kept");

    // A truncated timer: it resets, the rest stays.
    saved_2p_game();
    host_storage_corrupt("timer", HOST_CORRUPT_TRUNCATE);
    power_cycle();
    check(damage_is(6, 2, 0, 0) && counter_history()->count == 2, "game and history kept, timer truncated");
    check(!slate_timer_running(counter_timer()) && slate_timer_elapsed_ms(counter_timer(), render_now()) == 0,
          "timer reset");

    // Damaged settings: the defaults (1 player), so the 2P game no longer fits and starts fresh.
    saved_2p_game();
    host_storage_corrupt("settings", HOST_CORRUPT_FLIP);
    power_cycle();
    check(settings_are_defaults(), "settings are defaults");
    check(counter_game()->player_count == 1 && damage_is(0, 0, 0, 0) && counter_history()->count == 0,
          "fresh 1P game");

    // Garbage in every blob.
    saved_2p_game();
    host_storage_corrupt("settings", HOST_CORRUPT_GARBAGE);
    host_storage_corrupt("game", HOST_CORRUPT_GARBAGE);
    host_storage_corrupt("history", HOST_CORRUPT_TRUNCATE);
    host_storage_corrupt("timer", HOST_CORRUPT_GARBAGE);
    power_cycle();
    check(settings_are_defaults() && counter_game()->player_count == 1 && damage_is(0, 0, 0, 0), "defaults");
    check(counter_adjust(0, 1, render_now()) == 1, "usable");
    render_advance(SAVE_SETTLE_MS);   // and it saves again over the bad data
    power_cycle();
    check(damage_is(1, 0, 0, 0), "saved over the corrupt data");
    return render_save("persist-corrupt") && !s_failed;
}

// ---- Long names (owner decision 2026-12-19, step 1) ----

#define WWW "WWWWWWWWWWWWWWWW"
#define MMM "MMMMMMMMMMMMMMMM"
#define III "iiiiiiiiiiiiiiii"
#define GAT "Grand Admiral Th"
#define DSI "Darth Sidious"

// A game of `players` whose seats carry the given names and three icons each.
static void long_names_game(uint8_t players, const char *a, const char *b, const char *c, const char *d)
{
    game_begin(players);
    edit_t edit;
    edit_begin(&edit, players);
    const char *const names[4] = { a, b, c, d };
    for (uint8_t i = 0; i < players; i++) {
        set_name(&edit, i, names[i]);
        set_icons(&edit, i, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_AGGRESSION);
    }
    edit_commit(&edit);
    for (uint8_t i = 0; i < players; i++) {
        counter_adjust(i, (int16_t)(7 + 3 * i), render_now());
    }
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
}

static bool scene_names_1p_w(void)
{
    long_names_game(1, WWW, "", "", "");
    return render_save("names-1p-w") && !s_failed;
}

static bool scene_names_1p_gat(void)
{
    long_names_game(1, GAT, "", "", "");
    return render_save("names-1p-gat") && !s_failed;
}

static bool scene_names_1p_ds(void)
{
    long_names_game(1, DSI, "", "", "");
    return render_save("names-1p-ds") && !s_failed;
}

static bool scene_names_1p_i(void)
{
    long_names_game(1, III, "", "", "");
    return render_save("names-1p-i") && !s_failed;
}

// No battery: the widest room, 16 x 'M' and a tap so the running change shows under the name.
static bool scene_names_1p_m_no_battery(void)
{
    game_begin(1);
    edit_t edit;
    edit_begin(&edit, 1);
    edit.settings.battery_display = SLATE_BATTERY_DISPLAY_OFF;
    set_name(&edit, 0, MMM);
    set_icons(&edit, 0, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_AGGRESSION);
    set_color(&edit, 0, SLATE_PRESET_DEFAULT);
    edit_commit(&edit);
    counter_adjust(0, 37, render_now());
    ui_up();
    taps(360, 150, 3);
    return render_save("names-1p-m-no-battery") && !s_failed;
}

// The name's touch target in 1P: a hold on it opens the player card.
static bool scene_names_1p_hold(void)
{
    long_names_game(1, GAT, "", "", "");
    touch_hold(240, 32, 700, 250);
    check(ui_card_is_open() && strcmp(ui_card_top()->def->name, "player") == 0, "player card open");
    return render_save("names-1p-hold") && !s_failed;
}

static bool scene_names_2p_wm(void)
{
    long_names_game(2, MMM, WWW, "", "");
    return render_save("names-2p-wm") && !s_failed;
}

static bool scene_names_2p_ds(void)
{
    long_names_game(2, GAT, DSI, "", "");
    return render_save("names-2p-ds") && !s_failed;
}

static bool scene_names_2p_i(void)
{
    long_names_game(2, III, "Rey", "", "");
    return render_save("names-2p-i") && !s_failed;
}

static bool scene_names_4p_a(void)
{
    long_names_game(4, WWW, MMM, GAT, DSI);
    return render_save("names-4p-a") && !s_failed;
}

static bool scene_names_4p_b(void)
{
    long_names_game(4, III, GAT, WWW, MMM);
    return render_save("names-4p-b") && !s_failed;
}

static bool scene_names_3p(void)
{
    long_names_game(3, WWW, DSI, GAT, "");
    return render_save("names-3p") && !s_failed;
}

// The name hint hangs below a long name's row, and the name's touch target follows the text.
static bool scene_names_hint(void)
{
    long_names_game(4, WWW, MMM, GAT, DSI);
    touch_tap(120, 138, 100);   // Grand Admiral Th, the far-left seat (turned)
    return render_save("names-hint") && !s_failed;
}

static bool scene_names_history(void)
{
    long_names_game(4, WWW, MMM, GAT, DSI);
    for (uint8_t i = 0; i < 4; i++) {
        counter_adjust(i, 2, render_now() + 20000u * (i + 1u));
    }
    card_at(UI_CARD_HISTORY, SEAT_NEAR_4P);
    return render_save("names-history") && !s_failed;
}

static bool scene_names_history_portrait(void)
{
    long_names_game(2, WWW, GAT, "", "");
    for (uint8_t i = 0; i < 2; i++) {
        counter_adjust(i, 2, render_now() + 20000u * (i + 1u));
    }
    card_at(UI_CARD_HISTORY, SEAT_NEAR_2P);
    return render_save("names-history-portrait") && !s_failed;
}

static bool scene_names_player_card(void)
{
    long_names_game(4, WWW, MMM, GAT, DSI);
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    return render_save("names-player-card") && !s_failed;
}

static bool scene_names_player_portrait(void)
{
    long_names_game(2, WWW, MMM, "", "");
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_2P);
    return render_save("names-player-portrait") && !s_failed;
}

static bool scene_names_keyboard(void)
{
    long_names_game(4, WWW, MMM, GAT, DSI);
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    touch_tap(418, 92, 150);   // Edit name
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "keyboard") == 0, "keyboard open");
    return render_save("names-keyboard") && !s_failed;
}

static bool scene_names_keyboard_portrait(void)
{
    long_names_game(2, WWW, MMM, "", "");
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_2P);
    touch_tap(250, 92, 150);   // Edit name
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "keyboard") == 0, "keyboard open");
    return render_save("names-keyboard-portrait") && !s_failed;
}

static bool scene_names_color(void)
{
    long_names_game(4, WWW, MMM, GAT, DSI);
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    touch_tap(436, 236, 150);   // +
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "custom color") == 0, "custom color open");
    return render_save("names-color") && !s_failed;
}

static bool scene_names_color_portrait(void)
{
    long_names_game(2, WWW, MMM, "", "");
    card_at(UI_CARD_PLAYERS, SEAT_NEAR_2P);
    touch_tap(284, 370, 150);   // +
    check(ui_card_top() && strcmp(ui_card_top()->def->name, "custom color") == 0, "custom color open");
    return render_save("names-color-portrait") && !s_failed;
}

// ---- Battery in the hub (3P, 4P) ----

// A board of `players` with the battery at `percent` in the given mode and the timer on or off.
static void hub_battery_game(uint8_t players, int percent, uint8_t mode, bool timer_on, bool overtime)
{
    game_begin(players);
    host_battery_set(percent);
    edit_t edit;
    edit_begin(&edit, players);
    edit.settings.battery_display = mode;
    edit_commit(&edit);
    counter_set_timer_enabled(timer_on, render_now());
    if (timer_on) {
        timer_running_at_41_08();
    }
    ui_up();
    if (timer_on && overtime) {
        render_jump(55 * 60 * 1000 + (3 * 60 + 12) * 1000 + 300);
        render_advance(100);
    } else if (timer_on) {
        jump_to_41_08();
    }
}

static bool scene_hub_battery(void)
{
    hub_battery_game(4, 80, SLATE_BATTERY_DISPLAY_ICON_PERCENT, true, false);
    return render_save("hub-battery") && !s_failed;
}

static bool scene_hub_battery_100_overtime(void)
{
    hub_battery_game(4, 100, SLATE_BATTERY_DISPLAY_ICON_PERCENT, true, true);
    return render_save("hub-battery-100-overtime") && !s_failed;
}

static bool scene_hub_battery_timer_off(void)
{
    hub_battery_game(4, 80, SLATE_BATTERY_DISPLAY_ICON_PERCENT, false, false);
    return render_save("hub-battery-timer-off") && !s_failed;
}

static bool scene_hub_battery_timer_off_100(void)
{
    hub_battery_game(3, 100, SLATE_BATTERY_DISPLAY_ICON_PERCENT, false, false);
    return render_save("hub-battery-timer-off-100") && !s_failed;
}

static bool scene_hub_battery_icon(void)
{
    hub_battery_game(4, 35, SLATE_BATTERY_DISPLAY_ICON, true, false);
    bool ok = render_save("hub-battery-icon");
    counter_set_timer_enabled(false, render_now());
    render_advance(1100);
    return render_save("hub-battery-icon-timer-off") && ok && !s_failed;
}

// Settings change while the board is shown: off, unknown percent and back, each
// state only restyles when it changes.
static bool scene_hub_battery_states(void)
{
    hub_battery_game(4, 80, SLATE_BATTERY_DISPLAY_ICON_PERCENT, true, false);
    edit_t edit;
    edit_begin(&edit, 4);
    edit.settings.battery_display = SLATE_BATTERY_DISPLAY_OFF;
    edit_commit(&edit);
    render_advance(1100);
    bool ok = render_save("hub-battery-off");   // exactly the hub without a battery
    host_battery_set(-1);
    edit.settings.battery_display = SLATE_BATTERY_DISPLAY_ICON_PERCENT;
    edit_commit(&edit);
    render_advance(1100);
    ok = render_save("hub-battery-unknown") && ok;
    host_battery_set(64);
    render_advance(1100);
    return render_save("hub-battery-back") && ok && !s_failed;
}

// ---- Timer quick lengths (step 4) ----

// 75 while the timer runs: the length changes like a step and the countdown follows.
static bool scene_timer_quick(void)
{
    timer_41_08_board(4);
    card_at(UI_CARD_TIMER, SEAT_NEAR_4P);
    touch_tap(409, 174, 150);   // 75
    check(counter_settings()->timer_minutes == 75, "75 min");
    bool ok = render_save("timer-quick-75");
    touch_tap(291, 174, 150);   // 55
    check(counter_settings()->timer_minutes == 55, "55 min");
    return render_save("timer-quick-55") && ok && !s_failed;
}

// The length rolls over both ways: + at 90 gives 5, - at 5 gives 90.
static bool scene_timer_rollover(void)
{
    timer_41_08_board(4);
    card_at(UI_CARD_TIMER, SEAT_NEAR_4P);
    touch_tap(409, 174, 150);   // 75
    for (int i = 0; i < 3; i++) {
        touch_tap(432, 118, 150);   // +5: 80, 85, 90
    }
    check(counter_settings()->timer_minutes == 90, "90 min");
    bool ok = render_save("timer-rollover-90");
    touch_tap(432, 118, 150);   // + at 90
    check(counter_settings()->timer_minutes == 5, "5 min");
    ok = render_save("timer-rollover-5") && ok;
    touch_tap(268, 118, 150);   // - at 5
    check(counter_settings()->timer_minutes == 90, "90 min again");
    return ok && !s_failed;
}

static bool scene_timer_quick_portrait(void)
{
    timer_41_08_board(2);
    card_at(UI_CARD_TIMER, SEAT_NEAR_2P);
    touch_tap(234, 272, 150);   // 75
    check(counter_settings()->timer_minutes == 75, "75 min");
    bool ok = render_save("timer-quick-portrait-75");
    touch_tap(85, 272, 150);    // 55
    check(counter_settings()->timer_minutes == 55, "55 min");
    // A length that is neither: neither button is selected.
    touch_tap(274, 217, 150);   // +5
    check(counter_settings()->timer_minutes == 60, "60 min");
    return render_save("timer-quick-portrait-60") && ok && !s_failed;
}

// ---- The line under a number that reads as another upside down (6, 9, 66, 99 ...) ----

static uint8_t s_numbers_facing = SLATE_FACING_OPPOSITE;   // 2P: P2 turned (default) or upright

static bool line_of(uint8_t seat)
{
    return ui_counter_underline_shown(seat);
}

// A board of `players` with default colors and three icons, each seat on its damage.
static void line_board(uint8_t players, const uint8_t *damage)
{
    game_begin(players);
    edit_t edit;
    edit_begin(&edit, players);
    edit.settings.facing_2p = s_numbers_facing;
    for (uint8_t i = 0; i < players; i++) {
        set_color(&edit, i, SLATE_PRESET_DEFAULT);
        set_icons(&edit, i, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_AGGRESSION);
    }
    edit_commit(&edit);
    for (uint8_t i = 0; i < players; i++) {
        counter_adjust(i, (int16_t)damage[i], render_now());
    }
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
}

static bool scene_line_1p_9(void)
{
    const uint8_t d[] = { 6 };
    line_board(1, d);
    taps(360, 150, 3);   // 6 -> 9, running change +3
    check(counter_game()->damage[0] == 9 && line_of(0), "1P 9 has the line");
    return render_save("line-1p-9") && !s_failed;
}

// The line comes and goes with the number: 9 -> 10 (none), -> 9.
// 69, 88 and 8 read the same upside down: no line (the 9 beside them has one).
static bool scene_line_none(void)
{
    const uint8_t d[] = { 69, 88, 8, 9 };
    line_board(4, d);
    check(!line_of(0) && !line_of(1) && !line_of(2) && line_of(3), "69, 88 and 8 have none, 9 has");
    return render_save("line-none") && !s_failed;
}

static bool scene_line_follows_number(void)
{
    const uint8_t d[] = { 9 };
    line_board(1, d);
    check(line_of(0), "9 starts with the line");
    taps(360, 150, 1);
    check(counter_game()->damage[0] == 10 && !line_of(0), "9 -> 10 loses the line");
    taps(120, 150, 1);
    check(counter_game()->damage[0] == 9 && line_of(0), "10 -> 9 gets it back");
    return !s_failed;
}

// 2P, P2 turned: the near seat reaches 9 (running change +3) and the far seat stays on 6.
static bool scene_line_2p_6_9(void)
{
    const uint8_t d[] = { 6, 6 };
    line_board(2, d);
    taps(260, 380, 3);
    check(counter_game()->damage[0] == 9 && line_of(0) && line_of(1), "near 9 and far 6 have the line");
    return render_save("line-2p-6-9") && !s_failed;
}

// The other way round: the far seat reaches 9 (its plus half is the screen's left), the near seat is on 6.
static bool scene_line_2p_far_9(void)
{
    const uint8_t d[] = { 6, 6 };
    line_board(2, d);
    taps(60, 100, 3);
    check(counter_game()->damage[1] == 9 && line_of(0) && line_of(1), "far 9 and near 6 have the line");
    return render_save("line-2p-far-9") && !s_failed;
}

static bool scene_line_2p_same_way(void)
{
    s_numbers_facing = SLATE_FACING_SAME;
    const uint8_t d[] = { 6, 6 };
    line_board(2, d);
    s_numbers_facing = SLATE_FACING_OPPOSITE;
    taps(260, 380, 3);          // near 6 -> 9
    taps(260, 100, 3);          // P2 upright at the top: plus on the right
    check(counter_game()->damage[0] == 9 && counter_game()->damage[1] == 9, "both 9");
    check(line_of(0) && line_of(1), "both have the line");
    return render_save("line-2p-same-way") && !s_failed;
}

static bool scene_line_2p_99(void)
{
    const uint8_t d[] = { 97, 96 };
    line_board(2, d);
    taps(260, 380, 2);   // near 97 -> 99 with a running change
    taps(60, 100, 3);    // far 96 -> 99
    check(counter_game()->damage[0] == 99 && counter_game()->damage[1] == 99 && line_of(0) && line_of(1), "99 both");
    return render_save("line-2p-99") && !s_failed;
}

static bool scene_line_3p(void)
{
    const uint8_t d[] = { 63, 9, 6 };
    line_board(3, d);
    taps(P1_PLUS, 3);    // 63 -> 66
    taps(60, 60, 3);     // Osha (far left, turned) 6 -> 9
    check(counter_game()->damage[SEAT_P1] == 66 && counter_game()->damage[SEAT_P3] == 9, "66 and 9");
    check(line_of(0) && line_of(1) && line_of(2), "all three have the line");
    return render_save("line-3p") && !s_failed;
}

static bool scene_line_4p(void)
{
    const uint8_t d[] = { 66, 99, 6, 6 };
    line_board(4, d);
    taps(290, 100, 3);   // P4 6 -> 9, change +3
    taps(60, 60, 3);     // P3 6 -> 9, change +3
    check(counter_game()->damage[SEAT_P3] == 9 && counter_game()->damage[SEAT_P4] == 9, "9 and 9");
    for (uint8_t i = 0; i < 4; i++) {
        check(line_of(i), "every seat has the line");
    }
    return render_save("line-4p") && !s_failed;
}

// The same board with the change on the near seats and the digits swapped.
static bool scene_line_4p_near(void)
{
    const uint8_t d[] = { 6, 6, 99, 66 };
    line_board(4, d);
    taps(200, 260, 3);
    taps(440, 260, 3);
    check(counter_game()->damage[SEAT_P1] == 9 && counter_game()->damage[SEAT_P2] == 9, "9 and 9");
    return render_save("line-4p-near") && !s_failed;
}

// A 9 behind the ring menu: the line goes dim with the number.
static bool scene_line_ring(void)
{
    const uint8_t d[] = { 9, 66, 6, 99 };
    line_board(4, d);
    open_ring_at(HUB_NEAR_4P);
    check(line_of(0) && line_of(1) && line_of(2) && line_of(3), "all four lines stay behind the ring");
    bool ok = render_save("line-ring");
    ui_back();
    check(line_of(0), "the line is back after the ring");
    return ok && !s_failed;
}

// ---- Big numbers (step 5): two digits against everything around them ----

// A board with default colors and a visible running change: damage `from`, then
// `taps` taps on `x`, `y` (the plus half adds, the minus half takes away).
static uint8_t s_numbers_icons = 3;
   // how many of the three icons numbers_board gives each player

static void numbers_board(uint8_t players, uint8_t from_damage, int32_t x, int32_t y, int taps_count, const char *name)
{
    game_begin(players);
    edit_t edit;
    edit_begin(&edit, players);
    edit.settings.facing_2p = s_numbers_facing;
    for (uint8_t i = 0; i < players; i++) {
        set_color(&edit, i, SLATE_PRESET_DEFAULT);
        set_icons(&edit, i, SLATE_ICON_VILLAINY, s_numbers_icons >= 2 ? SLATE_ICON_COMMAND : SLATE_ICON_NONE,
                  s_numbers_icons >= 3 ? SLATE_ICON_AGGRESSION : SLATE_ICON_NONE);
        if (name) {
            set_name(&edit, i, name);
        }
    }
    edit_commit(&edit);
    for (uint8_t i = 0; i < players; i++) {
        counter_adjust(i, from_damage, render_now());
    }
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
    taps(x, y, taps_count);
    if (players == 2 && s_numbers_facing == SLATE_FACING_SAME) {
        taps(x, 480 - y, taps_count);   // P2, upright: plus on the right of the top half
    }
}

static bool scene_numbers_1p_88(void)
{
    numbers_board(1, 85, 360, 150, 3, "Dedra");
    check(counter_game()->damage[0] == 88, "88");
    return render_save("numbers-1p-88") && !s_failed;
}

static bool scene_numbers_1p_99(void)
{
    numbers_board(1, 96, 360, 150, 3, "Dedra");
    check(counter_game()->damage[0] == 99, "99");
    return render_save("numbers-1p-99") && !s_failed;
}

static bool scene_numbers_1p_20_minus(void)
{
    numbers_board(1, 23, 120, 150, 3, "Dedra");   // the minus half
    check(counter_game()->damage[0] == 20, "20");
    return render_save("numbers-1p-20-minus") && !s_failed;
}

// 2P: the near seat is the bottom; both seats show the same digits.
static bool scene_numbers_2p_88(void)
{
    numbers_board(2, 85, 260, 380, 3, "Dedra");
    check(counter_game()->damage[0] == 88, "88");
    return render_save("numbers-2p-88") && !s_failed;
}

static bool scene_numbers_2p_99(void)
{
    numbers_board(2, 96, 260, 380, 3, "Dedra");
    check(counter_game()->damage[0] == 99, "99");
    return render_save("numbers-2p-99") && !s_failed;
}

static bool scene_numbers_2p_20_minus(void)
{
    numbers_board(2, 23, 60, 380, 3, "Dedra");
    check(counter_game()->damage[0] == 20, "20");
    return render_save("numbers-2p-20-minus") && !s_failed;
}

// Step 1 of round two: one and two icons, the longest running change (+20), 99 and a long name.
static bool scene_numbers_1p_icons1(void)
{
    s_numbers_icons = 1;
    numbers_board(1, 79, 360, 150, 20, "Rey");
    s_numbers_icons = 3;
    check(counter_game()->damage[0] == 99, "99");
    return render_save("numbers-1p-icons1") && !s_failed;
}

static bool scene_numbers_1p_icons2_long_name(void)
{
    s_numbers_icons = 2;
    numbers_board(1, 79, 360, 150, 20, DSI);
    s_numbers_icons = 3;
    check(counter_game()->damage[0] == 99, "99");
    return render_save("numbers-1p-icons2-long-name") && !s_failed;
}

// 2P: a 22 px name that moved below the hub, 3 icons, 99 and +20.
static bool scene_numbers_2p_below_hub_22(void)
{
    numbers_board(2, 79, 260, 380, 20, GAT);
    check(counter_game()->damage[0] == 99, "99");
    return render_save("numbers-2p-below-hub-22") && !s_failed;
}

// 2P: one icon, a short name beside the hub at 22 px.
static bool scene_numbers_2p_icons1(void)
{
    s_numbers_icons = 1;
    numbers_board(2, 79, 260, 380, 20, "Rey");
    s_numbers_icons = 3;
    check(counter_game()->damage[0] == 99, "99");
    return render_save("numbers-2p-icons1") && !s_failed;
}

// ---- 2P facing "Same way": P2 upright, the hub and the seam battery at its bottom ----

static void facing_same_begin(void)
{
    s_numbers_facing = SLATE_FACING_SAME;
}

static void facing_same_end(void)
{
    s_numbers_facing = SLATE_FACING_OPPOSITE;
}

// A 2P game with P2 upright; names on or off.
static void game_same_way(bool names)
{
    game_begin(2);
    edit_t edit;
    edit_begin(&edit, 2);
    edit.settings.facing_2p = SLATE_FACING_SAME;
    edit.settings.names_shown = names;
    edit_commit(&edit);
}

static bool scene_facing_same_88(void)
{
    facing_same_begin();
    numbers_board(2, 85, 260, 380, 3, "Dedra");
    facing_same_end();
    check(counter_game()->damage[0] == 88 && counter_game()->damage[SEAT_FAR_2P] == 88, "88 both");
    return render_save("facing-same-88") && !s_failed;
}

static bool scene_facing_same_99_long_name(void)
{
    facing_same_begin();
    numbers_board(2, 79, 260, 380, 20, WWW);
    facing_same_end();
    check(counter_game()->damage[SEAT_FAR_2P] == 99, "99");
    return render_save("facing-same-99-long-name") && !s_failed;
}

static bool scene_facing_same_icons_names(void)
{
    facing_same_begin();
    s_numbers_icons = 3;
    numbers_board(2, 79, 260, 380, 20, GAT);
    facing_same_end();
    return render_save("facing-same-3-icons-gat") && !s_failed;
}

static bool scene_facing_same_1icon_minus(void)
{
    facing_same_begin();
    s_numbers_icons = 1;
    numbers_board(2, 23, 60, 380, 3, "Rey");   // the minus halves
    s_numbers_icons = 3;
    facing_same_end();
    check(counter_game()->damage[SEAT_FAR_2P] == 20, "20");
    return render_save("facing-same-1-icon-minus") && !s_failed;
}

// Hit areas follow what is drawn: P2's left half takes away, its right half adds, and a hold is 5.
static bool scene_facing_same_hit_areas(void)
{
    game_same_way(true);
    ui_up();
    taps(260, 100, 1);                 // P2, right half
    check(counter_game()->damage[SEAT_FAR_2P] == 1, "P2 right adds");
    taps(60, 100, 3);                  // P2, left half
    check(counter_game()->damage[SEAT_FAR_2P] == 0, "P2 left takes away (clamped at 0)");
    touch_hold(260, 100, 700, 250);    // P2, right half held
    check(counter_game()->damage[SEAT_FAR_2P] == 5, "P2 hold adds 5");
    touch_hold(60, 100, 700, 250);
    check(counter_game()->damage[SEAT_FAR_2P] == 0, "P2 hold takes away 5");
    taps(260, 380, 1);                 // P1 unchanged: right adds
    check(counter_game()->damage[SEAT_NEAR_2P] == 1, "P1 right adds");
    return render_save("facing-same-hit-areas") && !s_failed;
}

// Names off: P2's name spot (frame top right, now the screen's top right) still opens its card on a hold.
static bool scene_facing_same_names_off(void)
{
    game_same_way(false);
    ui_up();
    bool ok = render_save("facing-same-names-off");
    touch_hold(262, 24, 700, 250);   // P2's name spot, upright: top right
    check(ui_card_is_open() && strcmp(ui_card_top()->def->name, "player") == 0, "names off: hold opens P2's card");
    check(counter_game()->damage[SEAT_FAR_2P] == 0, "the hold counted nothing");
    return render_save("facing-same-names-off-card") && ok && !s_failed;
}

// The name's touch target in same-way P2 (names on): a hold on the name opens the card, facing P1.
static bool scene_facing_same_card(void)
{
    game_same_way(true);
    ui_up();
    card_at(UI_CARD_PLAYERS, SEAT_FAR_2P);
    return render_save("facing-same-card") && !s_failed;
}

static bool scene_facing_same_ring(void)
{
    game_same_way(true);
    ui_up();
    open_ring_for(SEAT_FAR_2P);
    return render_save("facing-same-ring") && !s_failed;
}

// 2P facing lives in Game setup, shown with 2 players selected there (not only in a 2P game).
// Landscape (a running 4P game): select 2, choose Same way; the game, scores and timer stay.
static bool scene_facing_setup(void)
{
    timer_41_08_board(4);
    counter_adjust(0, 7, render_now());
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_4P);
    bool ok = render_save("facing-setup-4p-selected");          // 4 selected: no facing row (as before)
    touch_tap(176, 100, 150);                                    // tile 2
    ok = render_save("facing-setup-landscape-opposite") && ok;
    touch_tap(380, 254, 150);                                    // 2P facing: Same way
    check(counter_settings()->facing_2p == SLATE_FACING_SAME, "same way saved at once");
    check(counter_game()->player_count == 4 && counter_game()->damage[0] == 7, "no new game");
    check(slate_timer_running(counter_timer()), "timer untouched");
    ok = render_save("facing-setup-landscape-same") && ok;
    touch_tap(328, 100, 150);                                    // tile 3: the row goes away again
    ok = render_save("facing-setup-3p-selected") && ok;
    return ok && !s_failed;
}

// Portrait (a running 2P game): Same way, then Back: the board shows P2 upright and nothing else changed.
static bool scene_facing_setup_portrait(void)
{
    timer_41_08_board(2);
    counter_adjust(SEAT_FAR_2P, 7, render_now());
    counter_adjust(SEAT_NEAR_2P, 3, render_now());
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_2P);
    bool ok = render_save("facing-setup-portrait-opposite");
    touch_tap(235, 408, 150);                                    // 2P facing: Same way
    check(counter_settings()->facing_2p == SLATE_FACING_SAME, "same way saved at once");
    ok = render_save("facing-setup-portrait-same") && ok;
    check(ui_back(), "back");
    render_advance(200);
    check(counter_game()->player_count == 2, "still 2 players");
    check(counter_game()->damage[SEAT_FAR_2P] == 7 && counter_game()->damage[SEAT_NEAR_2P] == 3, "scores kept");
    check(slate_timer_running(counter_timer()), "timer untouched");
    ok = render_save("facing-setup-board") && ok;
    // Another count selected: no row.
    card_at(UI_CARD_GAME_SETUP, SEAT_NEAR_2P);
    touch_tap(85, 228, 150);                                     // tile 3
    ok = render_save("facing-setup-portrait-3p-selected") && ok;
    return ok && !s_failed;
}

// Far seat (turned), with a long name that moved below the hub.
static bool scene_numbers_2p_far_88_long_name(void)
{
    numbers_board(2, 85, 60, 100, 3, WWW);   // the far seat's plus half is the screen's left
    check(counter_game()->damage[SEAT_FAR_2P] == 88, "88");
    return render_save("numbers-2p-far-88-long-name") && !s_failed;
}

// ---- 1P on light backgrounds (step 6): the menu button and the pill sit on black ----

static void solo_light(uint32_t bg, uint32_t text, bool overtime)
{
    game_begin(1);
    edit_t edit;
    edit_begin(&edit, 1);
    edit.preset->players[0].bg = bg;
    edit.preset->players[0].text = text;
    set_name(&edit, 0, "Dedra");
    set_icons(&edit, 0, SLATE_ICON_VILLAINY, SLATE_ICON_COMMAND, SLATE_ICON_NONE);
    edit_commit(&edit);
    counter_adjust(0, 14, render_now());
    timer_running_at_41_08();
    ui_up();
    if (overtime) {
        render_jump(55 * 60 * 1000 + (3 * 60 + 12) * 1000 + 300);
        render_advance(100);
    } else {
        jump_to_41_08();
    }
}

static bool scene_solo_white(void)
{
    solo_light(0xFFFFFF, 0x000000, false);
    return render_save("solo-white") && !s_failed;
}

static bool scene_solo_yellow(void)
{
    solo_light(SLATE_COLOR_PRESETS[SLATE_PRESET_YELLOW_BG].background, SLATE_COLOR_PRESETS[SLATE_PRESET_YELLOW_BG].text, false);
    return render_save("solo-yellow") && !s_failed;
}

static bool scene_solo_yellow_overtime_paused(void)
{
    solo_light(SLATE_COLOR_PRESETS[SLATE_PRESET_YELLOW_BG].background, SLATE_COLOR_PRESETS[SLATE_PRESET_YELLOW_BG].text, true);
    return render_save("solo-yellow-overtime") && !s_failed;
}

static bool scene_solo_default(void)
{
    solo_light(0x000000, 0xECEBF5, false);
    return render_save("solo-default") && !s_failed;
}

static bool scene_solo_blue_hint(void)
{
    solo_light(SLATE_COLOR_PRESETS[SLATE_PRESET_BLUE_BG].background, SLATE_COLOR_PRESETS[SLATE_PRESET_BLUE_BG].text, false);
    touch_tap(446, 286, 100);   // a tap on the menu button: the hint
    return render_save("solo-blue-hint") && !s_failed;
}

// ---- Names setting (step 7) ----

static void names_off_game(uint8_t players)
{
    game_begin(players);
    edit_t edit;
    edit_begin(&edit, players);
    edit.settings.names_shown = false;
    edit_commit(&edit);
    timer_running_at_41_08();
    ui_up();
    jump_to_41_08();
}

// Names off on the 4P board: nothing else moves; a tap on a name's spot counts, a hold opens the card.
static bool scene_names_off_4p(void)
{
    names_off_game(4);
    const uint8_t before = counter_game()->damage[SEAT_P2];
    taps(380, 182, 1);   // Kylo Ren's name spot (near right, plus half): +1, and no hint
    check(counter_game()->damage[SEAT_P2] == before + 1, "a tap on the name's spot counts");
    check(!ui_card_is_open(), "a tap does not open the card");
    render_advance(300);
    bool ok = render_save("names-off-4p");
    touch_hold(380, 182, 700, 250);
    check(ui_card_is_open() && strcmp(ui_card_top()->def->name, "player") == 0, "a hold on the spot opens the card");
    check(ui_card_top()->opener == SEAT_P2, "for Kylo Ren");
    check(counter_game()->damage[SEAT_P2] == before + 1, "the hold did not count");
    return ok && !s_failed;
}

// A far seat (turned): its name's spot is at the screen's bottom of that panel.
static bool scene_names_off_far(void)
{
    names_off_game(4);
    const uint8_t before = counter_game()->damage[SEAT_P3];
    touch_hold(120, 138, 700, 250);   // Osha's spot (far left, turned)
    check(ui_card_is_open() && ui_card_top()->opener == SEAT_P3, "far hold opens Osha's card");
    check(counter_game()->damage[SEAT_P3] == before, "no count");
    return render_save("names-off-far-card") && !s_failed;
}

static bool scene_names_off_2p(void)
{
    names_off_game(2);
    return render_save("names-off-2p") && !s_failed;
}

static bool scene_names_off_1p(void)
{
    names_off_game(1);
    const uint8_t before = counter_game()->damage[0];
    taps(300, 32, 1);   // the name's spot, plus half
    check(counter_game()->damage[0] == before + 1, "1P tap on the spot counts");
    bool ok = render_save("names-off-1p");
    touch_hold(240, 32, 700, 250);
    check(ui_card_is_open() && strcmp(ui_card_top()->def->name, "player") == 0, "1P hold opens the card");
    return ok && !s_failed;
}

// Turn it off in Settings (Off button), go back: the board has no names, the player card still does.
static bool scene_names_setting(void)
{
    game_begin(4);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_4P);
    touch_tap(412, 185, 150);   // Names: Off
    check(!counter_settings()->names_shown, "names off");
    bool ok = render_save("names-setting-off");
    check(ui_back(), "back");
    render_advance(200);
    ok = render_save("names-setting-board") && ok;
    touch_tap(380, 182, 150);   // Kylo Ren's name spot: counts
    card_at(UI_CARD_PLAYERS, SEAT_P2);
    ok = render_save("names-setting-card") && ok;   // the card keeps the name
    return ok && !s_failed;
}

static bool scene_names_setting_portrait(void)
{
    game_begin(2);
    ui_up();
    card_at(UI_CARD_SETTINGS, SEAT_NEAR_2P);
    touch_tap(234, 340, 150);   // Names: Off
    check(!counter_settings()->names_shown, "names off");
    return render_save("names-setting-portrait") && !s_failed;
}

static const scene_t SCENES[] = {
    { "persist-settings", scene_persist_settings },
    { "persist-player", scene_persist_player },
    { "persist-game", scene_persist_game },
    { "persist-reset", scene_persist_reset },
    { "persist-corrupt", scene_persist_corrupt },
    { "13-history-card", scene_history_card },
    { "history-portrait", scene_history_portrait },
    { "history-empty", scene_history_empty },
    { "history-scrolled", scene_history_scrolled },
    { "11-player-card", scene_player_card },
    { "player-portrait", scene_player_portrait },
    { "15-keyboard", scene_keyboard },
    { "keyboard-portrait", scene_keyboard_portrait },
    { "keyboard-123", scene_keyboard_123 },
    { "16-custom-color", scene_custom_color },
    { "custom-color-portrait", scene_custom_color_portrait },
    { "player-name-e2e", scene_player_name_e2e },
    { "player-pick-e2e", scene_player_pick_e2e },
    { "custom-color-e2e", scene_custom_color_e2e },
    { "08-reset-card", scene_reset_card },
    { "reset-card-timer-landscape", scene_reset_card_timer_landscape },
    { "reset-card-timer-portrait", scene_reset_card_timer_portrait },
    { "reset-keeps-timer-states", scene_reset_keeps_timer_states },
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
    { "charging-charged", scene_charged },
    { "charging-plugged-in", scene_plugged_in },
    { "charging-then-start", scene_charging_then_start },
    { "reset-e2e", scene_reset_e2e },
    { "reset-cancel", scene_reset_cancel },
    { "setup-start", scene_setup_start },
    { "timer-edit", scene_timer_edit },
    { "settings-edit", scene_settings_edit },
    { "01-boot", scene_boot },
    { "02-counter-1p", scene_counter_1p },
    { "03-counter-2p", scene_counter_2p },
    { "counter-2p-defaults", scene_counter_2p_defaults },
    { "counter-hold", scene_counter_hold },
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
    { "multitouch-counting", scene_multitouch_counting },
    { "multitouch-ring", scene_multitouch_ring },
    { "multitouch-objects", scene_multitouch_objects },
    { "names-off-4p", scene_names_off_4p },
    { "names-off-far", scene_names_off_far },
    { "names-off-2p", scene_names_off_2p },
    { "names-off-1p", scene_names_off_1p },
    { "names-setting", scene_names_setting },
    { "names-setting-portrait", scene_names_setting_portrait },
    { "solo-white", scene_solo_white },
    { "solo-yellow", scene_solo_yellow },
    { "solo-yellow-overtime", scene_solo_yellow_overtime_paused },
    { "solo-default", scene_solo_default },
    { "solo-blue-hint", scene_solo_blue_hint },
    { "line-1p-9", scene_line_1p_9 },
    { "line-follows-number", scene_line_follows_number },
    { "line-none", scene_line_none },
    { "line-2p-6-9", scene_line_2p_6_9 },
    { "line-2p-same-way", scene_line_2p_same_way },
    { "line-2p-far-9", scene_line_2p_far_9 },
    { "line-2p-99", scene_line_2p_99 },
    { "line-3p", scene_line_3p },
    { "line-4p", scene_line_4p },
    { "line-4p-near", scene_line_4p_near },
    { "line-ring", scene_line_ring },
    { "numbers-1p-88", scene_numbers_1p_88 },
    { "numbers-1p-99", scene_numbers_1p_99 },
    { "numbers-1p-20-minus", scene_numbers_1p_20_minus },
    { "numbers-2p-88", scene_numbers_2p_88 },
    { "numbers-2p-99", scene_numbers_2p_99 },
    { "numbers-2p-20-minus", scene_numbers_2p_20_minus },
    { "numbers-2p-far-88-long-name", scene_numbers_2p_far_88_long_name },
    { "facing-same-88", scene_facing_same_88 },
    { "facing-same-99-long-name", scene_facing_same_99_long_name },
    { "facing-same-3-icons-gat", scene_facing_same_icons_names },
    { "facing-same-1-icon-minus", scene_facing_same_1icon_minus },
    { "facing-same-hit-areas", scene_facing_same_hit_areas },
    { "facing-same-names-off", scene_facing_same_names_off },
    { "facing-same-card", scene_facing_same_card },
    { "facing-same-ring", scene_facing_same_ring },
    { "facing-setup", scene_facing_setup },
    { "facing-setup-portrait", scene_facing_setup_portrait },
    { "numbers-1p-icons1", scene_numbers_1p_icons1 },
    { "numbers-1p-icons2-long-name", scene_numbers_1p_icons2_long_name },
    { "numbers-2p-below-hub-22", scene_numbers_2p_below_hub_22 },
    { "numbers-2p-icons1", scene_numbers_2p_icons1 },
    { "timer-quick", scene_timer_quick },
    { "timer-rollover", scene_timer_rollover },
    { "timer-quick-portrait", scene_timer_quick_portrait },
    { "hub-battery", scene_hub_battery },
    { "hub-battery-100-overtime", scene_hub_battery_100_overtime },
    { "hub-battery-timer-off", scene_hub_battery_timer_off },
    { "hub-battery-timer-off-100", scene_hub_battery_timer_off_100 },
    { "hub-battery-icon", scene_hub_battery_icon },
    { "hub-battery-states", scene_hub_battery_states },
    { "names-1p-w", scene_names_1p_w },
    { "names-1p-ds", scene_names_1p_ds },
    { "names-1p-i", scene_names_1p_i },
    { "names-1p-m-no-battery", scene_names_1p_m_no_battery },
    { "names-1p-hold", scene_names_1p_hold },
    { "names-1p-gat", scene_names_1p_gat },
    { "names-2p-wm", scene_names_2p_wm },
    { "names-2p-ds", scene_names_2p_ds },
    { "names-2p-i", scene_names_2p_i },
    { "names-4p-a", scene_names_4p_a },
    { "names-4p-b", scene_names_4p_b },
    { "names-3p", scene_names_3p },
    { "names-hint", scene_names_hint },
    { "names-history", scene_names_history },
    { "names-history-portrait", scene_names_history_portrait },
    { "names-player-card", scene_names_player_card },
    { "names-player-portrait", scene_names_player_portrait },
    { "names-keyboard", scene_names_keyboard },
    { "names-keyboard-portrait", scene_names_keyboard_portrait },
    { "names-color", scene_names_color },
    { "names-color-portrait", scene_names_color_portrait },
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
