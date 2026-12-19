#include "render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_pack.h"
#include "host_hw.h"
#include "orientation.h"
#include "ui.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO_FAILURE_MSG 1
#include "stb_image_write.h"

#define START_TIME_MS 100000u
#define STEP_MS       10u

static uint32_t s_now;
static lv_display_t *s_disp;
static uint16_t s_buf[FRAME_NATIVE_W * FRAME_NATIVE_H];   // LVGL's full frame
static uint16_t s_frame[FRAME_NATIVE_W * FRAME_NATIVE_H]; // copy taken in flush
static char s_out_dir[512] = SCREENSHOT_OUT_DEFAULT;
static lv_indev_t *s_indev[RENDER_FINGERS];
static lv_timer_t *s_touch_timer;
static struct {
    bool pressed;
    lv_point_t native;   // the touch, in the panel's native coordinates
} s_finger[RENDER_FINGERS];

static uint32_t tick_cb(void)
{
    return s_now;
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    (void)area;
    memcpy(s_frame, px_map, sizeof(s_frame));
    lv_display_flush_ready(disp);
}

static void indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    const int finger = (int)(intptr_t)lv_indev_get_user_data(indev);
    data->point = s_finger[finger].native;   // native portrait, like the board's touch controller
    data->state = s_finger[finger].pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// Like the board (main/display.c): the devices are in event mode and one timer
// reads them all, at the period LVGL's own indev timer had (LV_DEF_REFR_PERIOD).
static void touch_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    for (int i = 0; i < RENDER_FINGERS; i++) {
        lv_indev_read(s_indev[i]);
    }
}

static void lvgl_up(void)
{
    s_now = START_TIME_MS;
    memset(s_finger, 0, sizeof(s_finger));
    lv_init();
    lv_tick_set_cb(tick_cb);

    s_disp = lv_display_create(FRAME_NATIVE_W, FRAME_NATIVE_H);
    lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(s_disp, s_buf, NULL, sizeof(s_buf), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(s_disp, flush_cb);

    for (int i = 0; i < RENDER_FINGERS; i++) {
        lv_indev_t *indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, indev_read_cb);
        lv_indev_set_user_data(indev, (void *)(intptr_t)i);
        lv_indev_set_display(indev, s_disp);
        lv_indev_set_mode(indev, LV_INDEV_MODE_EVENT);
        lv_timer_set_period(lv_indev_get_read_timer(indev), 60 * 1000);   // as on the board
        s_indev[i] = indev;
    }
    s_touch_timer = lv_timer_create(touch_timer_cb, LV_DEF_REFR_PERIOD, NULL);
}

void render_begin(void)
{
    host_storage_clear();
    lvgl_up();
}

void render_power_cycle(void)
{
    ui_stop();
    lv_deinit();
    lvgl_up();   // storage stays, like flash
}

lv_indev_t *const *render_indevs(void)
{
    return s_indev;
}

void render_set_rotation(lv_display_rotation_t rotation)
{
    lv_display_set_rotation(s_disp, rotation);
}

void render_set_landscape(bool landscape)
{
    render_set_rotation(landscape ? BOARD_LANDSCAPE_ROTATION : LV_DISPLAY_ROTATION_0);
}

uint32_t render_now(void)
{
    return s_now;
}

void render_advance(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += STEP_MS) {
        s_now += STEP_MS;
        lv_timer_handler();
    }
}

void render_jump(uint32_t ms)
{
    s_now += ms;
    lv_timer_handler();
}

// Logical (as the UI sees the screen) to native panel coordinates: the inverse
// of what LVGL does with a touch (and the mapping frame_pack_strip uses).
static void to_native(int finger, int32_t x, int32_t y)
{
    lv_point_t *n = &s_finger[finger].native;
    switch (lv_display_get_rotation(s_disp)) {
    case LV_DISPLAY_ROTATION_90:  n->x = y; n->y = FRAME_NATIVE_H - 1 - x; break;
    case LV_DISPLAY_ROTATION_270: n->x = FRAME_NATIVE_W - 1 - y; n->y = x; break;
    case LV_DISPLAY_ROTATION_180: n->x = FRAME_NATIVE_W - 1 - x; n->y = FRAME_NATIVE_H - 1 - y; break;
    default: n->x = x; n->y = y; break;
    }
}

void touch_finger_down(int finger, int32_t x, int32_t y)
{
    to_native(finger, x, y);
    s_finger[finger].pressed = true;
}

void touch_finger_move(int finger, int32_t x, int32_t y)
{
    to_native(finger, x, y);
}

void touch_finger_up(int finger)
{
    s_finger[finger].pressed = false;
}

void touch_down(int32_t x, int32_t y)
{
    touch_finger_down(0, x, y);
}

void touch_move(int32_t x, int32_t y)
{
    touch_finger_move(0, x, y);
}

void touch_up(void)
{
    touch_finger_up(0);
}

void touch_hold(int32_t x, int32_t y, uint32_t ms, uint32_t settle_ms)
{
    touch_down(x, y);
    render_advance(ms);
    touch_up();
    render_advance(settle_ms);
}

void touch_tap(int32_t x, int32_t y, uint32_t settle_ms)
{
    touch_hold(x, y, 60, settle_ms);
}

void render_set_output(const char *dir)
{
    snprintf(s_out_dir, sizeof(s_out_dir), "%s", dir);
}

// Expand RGB565 to 8 bits per channel by bit replication.
static void to_rgb(uint16_t c, uint8_t *out)
{
    const unsigned r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
    out[0] = (uint8_t)((r << 3) | (r >> 2));
    out[1] = (uint8_t)((g << 2) | (g >> 4));
    out[2] = (uint8_t)((b << 3) | (b >> 2));
}

// Pack the frame into native scanlines (as flush_frame does, strip by strip),
// then read the panel image back the way the board is viewed and compare with
// what LVGL drew. A mismatch means the rotation mapping is wrong.
static bool check_pack(int w, int h, lv_display_rotation_t rotation)
{
    static uint16_t native[FRAME_NATIVE_W * FRAME_NATIVE_H];
    const int rows = 20;   // BOARD_LCD_STRIP_ROWS
    for (int y = 0; y < FRAME_NATIVE_H; y += rows) {
        frame_pack_strip(s_frame, rotation, y, rows, &native[(size_t)y * FRAME_NATIVE_W], false);
    }
    for (int Y = 0; Y < h; Y++) {
        for (int X = 0; X < w; X++) {
            int nx = X, ny = Y;   // where logical (X, Y) lands on the panel
            switch (rotation) {
            case LV_DISPLAY_ROTATION_90:  nx = Y; ny = FRAME_NATIVE_H - 1 - X; break;
            case LV_DISPLAY_ROTATION_270: nx = FRAME_NATIVE_W - 1 - Y; ny = X; break;
            case LV_DISPLAY_ROTATION_180: nx = FRAME_NATIVE_W - 1 - X; ny = FRAME_NATIVE_H - 1 - Y; break;
            default: break;
            }
            if (native[(size_t)ny * FRAME_NATIVE_W + nx] != s_frame[(size_t)Y * w + X]) {
                fprintf(stderr, "pack mismatch at logical (%d,%d)\n", X, Y);
                return false;
            }
        }
    }
    return true;
}

bool render_save(const char *name)
{
    lv_refr_now(s_disp);
    const int w = lv_display_get_horizontal_resolution(s_disp);
    const int h = lv_display_get_vertical_resolution(s_disp);
    if (!check_pack(w, h, lv_display_get_rotation(s_disp))) {
        return false;
    }
    uint8_t *rgb = malloc((size_t)w * h * 3);
    if (!rgb) {
        return false;
    }
    for (int i = 0; i < w * h; i++) {
        to_rgb(s_frame[i], &rgb[(size_t)i * 3]);
    }
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s.png", s_out_dir, name);
    const int ok = stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb);
    if (!ok) {
        fprintf(stderr, "cannot write %s\n", path);
        return false;
    }
    printf("wrote %s\n", path);
    fflush(stdout);
    return true;
}
