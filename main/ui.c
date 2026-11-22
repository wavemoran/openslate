#include "ui.h"

#include "counter.h"
#include "esp_log.h"
#include "ui_internal.h"
#include "ui_theme.h"

static const char *TAG = "ui";

static ui_rotate_fn_t s_rotate;
static lv_obj_t *s_screen;
static lv_timer_t *s_tick;
static slate_layout_t s_layout;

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
    counter_poll(now);
}

void ui_rebuild(void)
{
    if (!slate_layout_compute(&s_layout, counter_game()->player_count)) {
        return;
    }
    // Turn the display first: the new screen is created at the new size.
    s_rotate(s_layout.width > s_layout.height);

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
}

void ui_start(lv_indev_t *touch, ui_rotate_fn_t rotate)
{
    s_rotate = rotate;
    lv_indev_set_long_press_time(touch, UI_HOLD_MS);
    s_tick = lv_timer_create(tick_cb, 1000, NULL);
    ui_rebuild();
}

void ui_open_ring(uint8_t opener_player)
{
    ui_ring_open(s_screen, &s_layout, opener_player);
}

bool ui_back(void)
{
    // Topmost first. TODO(cards): the cards register their own back here,
    // above the ring.
    if (ui_ring_is_open()) {
        ui_ring_close();
        return true;
    }
    return false;
}

void ui_open_card(ui_card_t card, uint8_t opener_player)
{
    ESP_LOGI(TAG, "card %d requested by player %d", (int)card, opener_player + 1);
    // TODO(cards): open the card facing the opener (SPEC section 7). It covers
    // the ring; back returns to the ring.
}

void ui_open_player_card(uint8_t player)
{
    ESP_LOGI(TAG, "player card requested for player %d", player + 1);
    // TODO(cards): open the player card (SPEC section 7, card 11).
}
