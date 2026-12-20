#include "ui.h"

#include <string.h>

#include "counter.h"
#include "esp_log.h"
#include "orientation.h"
#include "ui_card.h"
#include "ui_cards.h"
#include "ui_internal.h"
#include "ui_theme.h"

static const char *TAG = "ui";

static ui_rotate_fn_t s_rotate;
static lv_obj_t *s_screen;
static lv_timer_t *s_tick;
static slate_layout_t s_layout;
static ui_brightness_fn_t s_brightness;
static lv_display_rotation_t s_rotation = LV_DISPLAY_ROTATION_0;
static lv_indev_t *s_touch[UI_TOUCH_COUNT];
static lv_obj_t *s_overlay_prev;
static lv_display_rotation_t s_overlay_prev_rotation;

lv_display_rotation_t ui_rotation(void)
{
    return s_rotation;
}

void ui_rotate(lv_display_rotation_t rotation)
{
    if (s_rotate) {
        s_rotate(rotation);
    }
    s_rotation = rotation;
}

const slate_layout_t *ui_board_layout(void)
{
    return &s_layout;
}

void ui_set_brightness_fn(ui_brightness_fn_t fn)
{
    s_brightness = fn;
}

void ui_set_rotate_fn(ui_rotate_fn_t fn, lv_display_rotation_t current)
{
    s_rotate = fn;
    s_rotation = current;
}

bool ui_is_started(void)
{
    return s_screen != NULL;
}

void ui_apply_brightness(int percent)
{
    if (s_brightness) {
        s_brightness(percent);
    }
}

lv_obj_t *ui_overlay_new(lv_display_rotation_t rotation)
{
    if (!s_overlay_prev) {
        s_overlay_prev = lv_screen_active();
        s_overlay_prev_rotation = s_rotation;
    }
    ui_rotate(rotation);
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    return screen;
}

void ui_overlay_show(lv_obj_t *overlay)
{
    lv_screen_load(overlay);
}

void ui_overlay_end(lv_obj_t *overlay)
{
    if (!s_overlay_prev) {
        return;
    }
    ui_rotate(s_overlay_prev_rotation);
    lv_screen_load(s_overlay_prev);
    lv_obj_delete(overlay);
    s_overlay_prev = NULL;
}

lv_obj_t *ui_plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

static void tick_cb(lv_timer_t *timer)
{
    (void)timer;
    const uint32_t now = lv_tick_get();
    ui_hub_tick(now);
    ui_ring_tick(now);
    ui_card_tick(now);
    counter_poll(now);
}

void ui_rebuild(void)
{
    if (!slate_layout_compute_facing(&s_layout, counter_game()->player_count,
                                     counter_settings()->facing_2p == SLATE_FACING_SAME)) {
        return;
    }
    // Turn the display first: the new screen is created at the new size.
    ui_rotate(s_layout.width > s_layout.height ? BOARD_LANDSCAPE_ROTATION : LV_DISPLAY_ROTATION_0);

    lv_obj_t *old = s_screen ? s_screen : lv_screen_active();
    ui_ring_destroy();
    ui_counter_destroy();
    ui_hub_destroy();

    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, UI_COLOR_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    ui_counter_build(screen, &s_layout);
    ui_hub_build(screen, &s_layout);
    ui_hub_tick(lv_tick_get());

    lv_screen_load(screen);
    s_screen = screen;
    if (old && old != screen) {
        lv_obj_delete(old);
    }
    ui_card_discard_all();   // cards open over the old board are gone with it
}

int ui_finger_index(void)
{
    const lv_indev_t *active = lv_indev_active();
    for (int i = 0; i < UI_TOUCH_COUNT; i++) {
        if (active && s_touch[i] == active) {
            return i;
        }
    }
    return -1;
}

bool ui_on_active_screen(lv_obj_t *obj)
{
    return obj && lv_obj_get_screen(obj) == lv_screen_active();
}

bool ui_owner_take(ui_owner_t *owner)
{
    lv_indev_t *active = lv_indev_active();
    if (owner->indev && !owner->released && owner->indev != active &&
        lv_indev_get_state(owner->indev) == LV_INDEV_STATE_PRESSED) {
        return false;   // the other finger still holds it
    }
    owner->indev = active;
    owner->released = false;
    return true;
}

bool ui_owner_is(const ui_owner_t *owner)
{
    return owner->indev != NULL && owner->indev == lv_indev_active();
}

void ui_owner_release(ui_owner_t *owner)
{
    owner->released = true;
}

void ui_owner_drop(ui_owner_t *owner)
{
    owner->indev = NULL;
    owner->released = false;
}

void ui_start(lv_indev_t *const touch[UI_TOUCH_COUNT], ui_rotate_fn_t rotate)
{
    s_rotate = rotate;
    for (int i = 0; i < UI_TOUCH_COUNT; i++) {
        s_touch[i] = touch[i];
        lv_indev_set_long_press_time(touch[i], UI_HOLD_MS);
    }
    s_tick = lv_timer_create(tick_cb, 1000, NULL);
    ui_apply_brightness(counter_settings()->brightness);
    ui_rebuild();
}

void ui_stop(void)
{
    ui_card_discard_all();
    ui_ring_destroy();
    ui_counter_destroy();
    ui_hub_destroy();
    if (s_tick) {
        lv_timer_delete(s_tick);
        s_tick = NULL;
    }
    if (s_screen) {
        lv_obj_delete(s_screen);
        s_screen = NULL;
    }
    s_rotation = LV_DISPLAY_ROTATION_0;
    s_overlay_prev = NULL;
    memset(s_touch, 0, sizeof(s_touch));
}

void ui_open_ring(uint8_t opener_player)
{
    ui_ring_open(s_screen, &s_layout, opener_player);
}

bool ui_back(void)
{
    // An overlay (power-off or charging screen) is up: the screens under it must
    // stay as they are, or ending the overlay would load a deleted screen.
    if (s_overlay_prev) {
        return false;
    }
    // Topmost first: the cards, then the ring.
    if (ui_card_pop()) {
        return true;
    }
    if (ui_ring_is_open()) {
        ui_ring_close();
        return true;
    }
    return false;
}

// Open a first card in place of the ring (if it is open), and remember that it
// came from there.
static void open_first_card(const ui_card_def_t *def, uint8_t opener, void *arg)
{
    const bool from_ring = ui_ring_is_open();
    ui_ring_close();
    ui_card_ctx_t *card = ui_card_push(def, opener, arg);
    if (card) {
        card->from_ring = from_ring;
    }
}

void ui_open_card(ui_card_t card, uint8_t opener_player)
{
    ESP_LOGI(TAG, "card %d requested by player %d", (int)card, opener_player + 1);
    const ui_card_def_t *def = NULL;
    switch (card) {
    case UI_CARD_HISTORY:    def = &UI_CARD_DEF_HISTORY; break;
    case UI_CARD_TIMER:      def = &UI_CARD_DEF_TIMER; break;
    case UI_CARD_GAME_SETUP: def = &UI_CARD_DEF_GAME_SETUP; break;
    case UI_CARD_SETTINGS:   def = &UI_CARD_DEF_SETTINGS; break;
    case UI_CARD_RESET:      def = &UI_CARD_DEF_RESET; break;
    case UI_CARD_PLAYERS:    ui_open_player_card(opener_player); return;
    }
    if (def) {
        open_first_card(def, opener_player, NULL);
    }
}

void ui_open_player_card(uint8_t player)
{
    ESP_LOGI(TAG, "player card requested for player %d", player + 1);
    open_first_card(&UI_CARD_DEF_PLAYER, player, (void *)(uintptr_t)player);
}
