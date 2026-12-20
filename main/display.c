// Display, touch and LVGL bring-up for the Waveshare ESP32-S3-Touch-LCD-3.5B.
//
// The AXS15231B panel, its init table and the touch read follow Waveshare's
// example code for this board (github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5B,
// examples/factory/components/esp32_s3_touch_lcd_3_5b, Apache-2.0).
#include "display.h"

#include <string.h>

#include "board.h"
#include "driver/ledc.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_io_expander_tca9554.h"
#include "esp_lcd_axs15231b.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_rom_gpio.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "frame_pack.h"
#include "slate_touch.h"
#include "soc/gpio_sig_map.h"

static const char *TAG = "display";

#define BACKLIGHT_LEDC_TIMER    LEDC_TIMER_0
#define BACKLIGHT_LEDC_CHANNEL  LEDC_CHANNEL_0
#define BACKLIGHT_DUTY_MAX      1023                 // 10 bit
#define TOUCH_I2C_TIMEOUT_MS    20
#define STRIP_BUFFERS           2
#define STRIP_BYTES             (BOARD_LCD_H_RES * BOARD_LCD_STRIP_ROWS * (int)sizeof(uint16_t))
#define FRAME_BYTES             (BOARD_LCD_H_RES * BOARD_LCD_V_RES * (int)sizeof(uint16_t))
#define STRIP_TIMEOUT_MS        1000
#define PANEL_SETTLE_MS         60     // a few panel refreshes (about 17 ms each) and the pixels settling
#define TOUCH_OWN_TIMER_MS      (60 * 1000)   // an event-mode indev's own read timer: never needed

static i2c_master_bus_handle_t s_i2c;
static esp_io_expander_handle_t s_expander;
static esp_lcd_panel_io_handle_t s_lcd_io;
static esp_lcd_panel_handle_t s_panel;
static lv_display_t *s_disp;
static i2c_master_dev_handle_t s_touch_dev;
static slate_touch_t s_touch;                // LVGL task only
static slate_touch_poll_t s_touch_poll;      // LVGL task only
static uint32_t s_touch_period_ms;           // its period now; LVGL task only
static lv_indev_t *s_indev[DISPLAY_TOUCH_COUNT];
static slate_touch_result_t s_touch_result;  // what the last read said; LVGL task only
static volatile bool s_touch_active;         // any finger; written on the LVGL task, read from any task
static volatile uint32_t s_last_touch_ms;    // time of the last pressed read; same writer and readers

static uint16_t *s_strip[STRIP_BUFFERS];   // internal DMA RAM
static SemaphoreHandle_t s_strip_free;     // counts free strip buffers

i2c_master_bus_handle_t display_i2c_bus(void) { return s_i2c; }
esp_io_expander_handle_t display_io_expander(void) { return s_expander; }

// ---- I2C and expander ----

static void i2c_init(void)
{
    const i2c_master_bus_config_t cfg = {
        .i2c_port = BOARD_I2C_PORT,
        .sda_io_num = BOARD_PIN_I2C_SDA,
        .scl_io_num = BOARD_PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &s_i2c));
}

#define EXIO(n) (1u << (n))

// Resets the LCD and the touch controller (both on EXIO1) and parks the parts
// we don't use: camera powered down, SD card deselected, speaker amplifier off.
static void expander_init(void)
{
    ESP_ERROR_CHECK(esp_io_expander_new_i2c_tca9554(s_i2c, BOARD_I2C_ADDR_TCA9554, &s_expander));
    const uint32_t outputs = EXIO(BOARD_EXIO_CAM_PWDN) | EXIO(BOARD_EXIO_LCD_RST) |
                             EXIO(BOARD_EXIO_SD_CS) | EXIO(BOARD_EXIO_PA_CTRL);
    // The driver refuses levels on input pins, so the direction comes first. The
    // TCA9554 powers up with its output latch high, so for a moment every output
    // is high; only the amplifier enable minds, and it is cleared straight away.
    ESP_ERROR_CHECK(esp_io_expander_set_dir(s_expander, outputs, IO_EXPANDER_OUTPUT));
    ESP_ERROR_CHECK(esp_io_expander_set_level(s_expander,
                    EXIO(BOARD_EXIO_PA_CTRL) | EXIO(BOARD_EXIO_LCD_RST), 0));
    ESP_ERROR_CHECK(esp_io_expander_set_level(s_expander,
                    EXIO(BOARD_EXIO_CAM_PWDN) | EXIO(BOARD_EXIO_SD_CS), 1));
    ESP_ERROR_CHECK(esp_io_expander_set_dir(s_expander,
                    EXIO(BOARD_EXIO_TP_INT) | EXIO(BOARD_EXIO_RTC_INT) | EXIO(BOARD_EXIO_AXP_IRQ) |
                    EXIO(BOARD_EXIO_POWER_KEY), IO_EXPANDER_INPUT));
    vTaskDelay(pdMS_TO_TICKS(BOARD_LCD_RESET_LOW_MS));
    ESP_ERROR_CHECK(esp_io_expander_set_level(s_expander, EXIO(BOARD_EXIO_LCD_RST), 1));
    vTaskDelay(pdMS_TO_TICKS(BOARD_LCD_RESET_RECOVER_MS));
}

// ---- Backlight ----

_Static_assert(BOARD_PIN_BACKLIGHT == GPIO_NUM_6,
               "bootloader_components/backlight_off drives GPIO6 low at power-on: update it with the pin");

// Before a restart: drive the backlight pin low as a plain GPIO output and hold
// the pad, so it stays low through the reset (a floating pin lights the
// backlight). backlight_init releases the hold. Call it with the brightness 0.
void display_backlight_hold_off(void)
{
    ledc_stop(LEDC_LOW_SPEED_MODE, BACKLIGHT_LEDC_CHANNEL, 0);   // the PWM output idles low: low now
    gpio_set_level(BOARD_PIN_BACKLIGHT, 0);                      // the latch low before the pad takes it
    esp_rom_gpio_connect_out_signal(BOARD_PIN_BACKLIGHT, SIG_GPIO_OUT_IDX, false, false);   // plain GPIO output
    gpio_set_direction(BOARD_PIN_BACKLIGHT, GPIO_MODE_OUTPUT);
    gpio_hold_en(BOARD_PIN_BACKLIGHT);
}

static void backlight_init(void)
{
    // A previous run may have left the pad held low (display_backlight_hold_off
    // survives resets, also a flash or a crash). Always release it, but only
    // with the pin driven low as a plain GPIO, so there is no glitch; the PWM
    // takes the pin over at duty 0 (ledc_channel_config sets the duty before it
    // routes the signal to the pin).
    gpio_set_level(BOARD_PIN_BACKLIGHT, 0);
    gpio_set_direction(BOARD_PIN_BACKLIGHT, GPIO_MODE_OUTPUT);
    gpio_hold_dis(BOARD_PIN_BACKLIGHT);
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = BACKLIGHT_LEDC_TIMER,
        .freq_hz = BOARD_BACKLIGHT_FREQ_HZ,
        // RC_FAST keeps running in light sleep (the default clocks stop).
        .clk_cfg = LEDC_USE_RC_FAST_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    const ledc_channel_config_t channel = {
        .gpio_num = BOARD_PIN_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = BACKLIGHT_LEDC_CHANNEL,
        .timer_sel = BACKLIGHT_LEDC_TIMER,
        .duty = 0,
        // Keep the PWM output running while the chip light-sleeps.
        .sleep_mode = LEDC_SLEEP_MODE_KEEP_ALIVE,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
}

void display_set_brightness(int percent)
{
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BACKLIGHT_LEDC_CHANNEL, percent * BACKLIGHT_DUTY_MAX / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BACKLIGHT_LEDC_CHANNEL);
}

// ---- Panel ----

// AXS15231B init table, from Waveshare's BSP for this board (hardware data:
// vendor register settings for this panel). Sent after the driver's own
// sleep-out, MADCTL and COLMOD (RGB, 16 bpp).
static const axs15231b_lcd_init_cmd_t LCD_INIT_CMDS[] = {
    {0xBB, (const uint8_t[]){0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5A, 0xA5}, 8, 0},
    {0xA0, (const uint8_t[]){0xC0, 0x10, 0x00, 0x02, 0x00, 0x00, 0x04, 0x3F, 0x20, 0x05, 0x3F, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00}, 17, 0},
    {0xA2, (const uint8_t[]){0x30, 0x3C, 0x24, 0x14, 0xD0, 0x20, 0xFF, 0xE0, 0x40, 0x19, 0x80, 0x80, 0x80, 0x20, 0xf9, 0x10, 0x02, 0xff, 0xff, 0xF0, 0x90, 0x01, 0x32, 0xA0, 0x91, 0xE0, 0x20, 0x7F, 0xFF, 0x00, 0x5A}, 31, 0},
    {0xD0, (const uint8_t[]){0xE0, 0x40, 0x51, 0x24, 0x08, 0x05, 0x10, 0x01, 0x20, 0x15, 0x42, 0xC2, 0x22, 0x22, 0xAA, 0x03, 0x10, 0x12, 0x60, 0x14, 0x1E, 0x51, 0x15, 0x00, 0x8A, 0x20, 0x00, 0x03, 0x3A, 0x12}, 30, 0},
    {0xA3, (const uint8_t[]){0xA0, 0x06, 0xAa, 0x00, 0x08, 0x02, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x55, 0x55}, 22, 0},
    {0xC1, (const uint8_t[]){0x31, 0x04, 0x02, 0x02, 0x71, 0x05, 0x24, 0x55, 0x02, 0x00, 0x41, 0x00, 0x53, 0xFF, 0xFF, 0xFF, 0x4F, 0x52, 0x00, 0x4F, 0x52, 0x00, 0x45, 0x3B, 0x0B, 0x02, 0x0d, 0x00, 0xFF, 0x40}, 30, 0},
    {0xC3, (const uint8_t[]){0x00, 0x00, 0x00, 0x50, 0x03, 0x00, 0x00, 0x00, 0x01, 0x80, 0x01}, 11, 0},
    {0xC4, (const uint8_t[]){0x00, 0x24, 0x33, 0x80, 0x00, 0xea, 0x64, 0x32, 0xC8, 0x64, 0xC8, 0x32, 0x90, 0x90, 0x11, 0x06, 0xDC, 0xFA, 0x00, 0x00, 0x80, 0xFE, 0x10, 0x10, 0x00, 0x0A, 0x0A, 0x44, 0x50}, 29, 0},
    {0xC5, (const uint8_t[]){0x18, 0x00, 0x00, 0x03, 0xFE, 0x3A, 0x4A, 0x20, 0x30, 0x10, 0x88, 0xDE, 0x0D, 0x08, 0x0F, 0x0F, 0x01, 0x3A, 0x4A, 0x20, 0x10, 0x10, 0x00}, 23, 0},
    {0xC6, (const uint8_t[]){0x05, 0x0A, 0x05, 0x0A, 0x00, 0xE0, 0x2E, 0x0B, 0x12, 0x22, 0x12, 0x22, 0x01, 0x03, 0x00, 0x3F, 0x6A, 0x18, 0xC8, 0x22}, 20, 0},
    {0xC7, (const uint8_t[]){0x50, 0x32, 0x28, 0x00, 0xa2, 0x80, 0x8f, 0x00, 0x80, 0xff, 0x07, 0x11, 0x9c, 0x67, 0xff, 0x24, 0x0c, 0x0d, 0x0e, 0x0f}, 20, 0},
    {0xC9, (const uint8_t[]){0x33, 0x44, 0x44, 0x01}, 4, 0},
    {0xCF, (const uint8_t[]){0x2C, 0x1E, 0x88, 0x58, 0x13, 0x18, 0x56, 0x18, 0x1E, 0x68, 0x88, 0x00, 0x65, 0x09, 0x22, 0xC4, 0x0C, 0x77, 0x22, 0x44, 0xAA, 0x55, 0x08, 0x08, 0x12, 0xA0, 0x08}, 27, 0},
    {0xD5, (const uint8_t[]){0x40, 0x8E, 0x8D, 0x01, 0x35, 0x04, 0x92, 0x74, 0x04, 0x92, 0x74, 0x04, 0x08, 0x6A, 0x04, 0x46, 0x03, 0x03, 0x03, 0x03, 0x82, 0x01, 0x03, 0x00, 0xE0, 0x51, 0xA1, 0x00, 0x00, 0x00}, 30, 0},
    {0xD6, (const uint8_t[]){0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE, 0x93, 0x00, 0x01, 0x83, 0x07, 0x07, 0x00, 0x07, 0x07, 0x00, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x00, 0x84, 0x00, 0x20, 0x01, 0x00}, 30, 0},
    {0xD7, (const uint8_t[]){0x03, 0x01, 0x0b, 0x09, 0x0f, 0x0d, 0x1E, 0x1F, 0x18, 0x1d, 0x1f, 0x19, 0x40, 0x8E, 0x04, 0x00, 0x20, 0xA0, 0x1F}, 19, 0},
    {0xD8, (const uint8_t[]){0x02, 0x00, 0x0a, 0x08, 0x0e, 0x0c, 0x1E, 0x1F, 0x18, 0x1d, 0x1f, 0x19}, 12, 0},
    {0xD9, (const uint8_t[]){0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F}, 12, 0},
    {0xDD, (const uint8_t[]){0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F}, 12, 0},
    {0xDF, (const uint8_t[]){0x44, 0x73, 0x4B, 0x69, 0x00, 0x0A, 0x02, 0x90}, 8, 0},
    {0xE0, (const uint8_t[]){0x3B, 0x28, 0x10, 0x16, 0x0c, 0x06, 0x11, 0x28, 0x5c, 0x21, 0x0D, 0x35, 0x13, 0x2C, 0x33, 0x28, 0x0D}, 17, 0},
    {0xE1, (const uint8_t[]){0x37, 0x28, 0x10, 0x16, 0x0b, 0x06, 0x11, 0x28, 0x5C, 0x21, 0x0D, 0x35, 0x14, 0x2C, 0x33, 0x28, 0x0F}, 17, 0},
    {0xE2, (const uint8_t[]){0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D}, 17, 0},
    {0xE3, (const uint8_t[]){0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x32, 0x2F, 0x0F}, 17, 0},
    {0xE4, (const uint8_t[]){0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D}, 17, 0},
    {0xE5, (const uint8_t[]){0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0F}, 17, 0},
    {0xA4, (const uint8_t[]){0x85, 0x85, 0x95, 0x82, 0xAF, 0xAA, 0xAA, 0x80, 0x10, 0x30, 0x40, 0x40, 0x20, 0xFF, 0x60, 0x30}, 16, 0},
    {0xA4, (const uint8_t[]){0x85, 0x85, 0x95, 0x85}, 4, 0},
    {0xBB, (const uint8_t[]){0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, 8, 0},
    {0x13, (const uint8_t[]){0x00}, 0, 0},
    {0x11, (const uint8_t[]){0x00}, 0, 120},
    {0x2C, (const uint8_t[]){0x00, 0x00, 0x00, 0x00}, 4, 0},
};

// Runs in the SPI ISR when a strip has been sent: its buffer is free again.
static bool IRAM_ATTR on_strip_sent(esp_lcd_panel_io_handle_t io,
                                    esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    (void)io;
    (void)edata;
    (void)user_ctx;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_strip_free, &woken);
    return woken == pdTRUE;
}

// Send one all-black frame (RGB565 black is 0x0000 in any byte order). The
// panel's RAM holds whatever was there before (the last picture, or noise after
// a power-on), and it shows that as soon as the display is on and the light is
// lit. Both callers keep the light off until their own first frame is out.
static void panel_send_black(void)
{
    for (int i = 0; i < STRIP_BUFFERS; i++) {
        memset(s_strip[i], 0, STRIP_BYTES);
    }
    int next = 0;
    for (int y = 0; y < BOARD_LCD_V_RES; y += BOARD_LCD_STRIP_ROWS) {
        const int rows = LV_MIN(BOARD_LCD_STRIP_ROWS, BOARD_LCD_V_RES - y);
        if (xSemaphoreTake(s_strip_free, pdMS_TO_TICKS(STRIP_TIMEOUT_MS)) != pdTRUE) {
            abort();   // as flush_frame: the buffer may belong to a hung DMA
        }
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, y, BOARD_LCD_H_RES, y + rows, s_strip[next]));
        next = (next + 1) % STRIP_BUFFERS;
    }
    for (int i = 0; i < STRIP_BUFFERS; i++) {   // wait until the last strips are out
        if (xSemaphoreTake(s_strip_free, pdMS_TO_TICKS(STRIP_TIMEOUT_MS)) != pdTRUE) {
            abort();
        }
    }
    for (int i = 0; i < STRIP_BUFFERS; i++) {
        xSemaphoreGive(s_strip_free);
    }
}

static void panel_init(void)
{
    s_strip_free = xSemaphoreCreateCounting(STRIP_BUFFERS, STRIP_BUFFERS);
    assert(s_strip_free);
    for (int i = 0; i < STRIP_BUFFERS; i++) {
        s_strip[i] = heap_caps_malloc(STRIP_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        assert(s_strip[i]);
    }

    const spi_bus_config_t bus = AXS15231B_PANEL_BUS_QSPI_CONFIG(
        BOARD_PIN_LCD_SCLK, BOARD_PIN_LCD_D0, BOARD_PIN_LCD_D1, BOARD_PIN_LCD_D2, BOARD_PIN_LCD_D3,
        STRIP_BYTES);
    ESP_ERROR_CHECK(spi_bus_initialize(BOARD_LCD_SPI_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io_cfg = AXS15231B_PANEL_IO_QSPI_CONFIG(BOARD_PIN_LCD_CS, on_strip_sent, NULL);
    io_cfg.pclk_hz = BOARD_LCD_PCLK_HZ;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BOARD_LCD_SPI_HOST, &io_cfg, &s_lcd_io));

    axs15231b_vendor_config_t vendor = {
        .init_cmds = LCD_INIT_CMDS,
        .init_cmds_size = sizeof(LCD_INIT_CMDS) / sizeof(LCD_INIT_CMDS[0]),
        .flags.use_qspi_interface = 1,
    };
    const esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = BOARD_PIN_LCD_RST,   // NC: reset was pulsed on EXIO1
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_axs15231b(s_lcd_io, &panel_cfg, &s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));   // software reset (no reset GPIO)
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    panel_send_black();   // before the display is on: nothing but black is ever shown first
    // The driver wires disp_on_off to a function whose argument means "off",
    // so false turns the display on (Waveshare's code does the same).
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, false));
}

// ---- Flush ----

// THE flush strategy (SPEC section 1, docs/hardware.md). The AXS15231B on QSPI
// has no usable row-address command: every frame has to start at row 0 and run
// on in order (the driver sends RAMWR for the first strip, RAMWRC after). So
// LVGL renders into one full-frame buffer in PSRAM (LV_DISPLAY_RENDER_MODE_DIRECT:
// only the changed areas are redrawn, in place), and once the last area of a
// refresh is drawn the flush sends the WHOLE frame,
// packed (software rotation, byte swap) into internal-DMA strips, two strips in
// flight: pack one while the previous is on the wire.
//
// TODO: measure on the device whether partial windows (a dirty rectangle at an
// arbitrary row) work, or whether the controller's column/row window can be set
// some other way. Until then a one-digit tap costs a full-frame transfer
// (about 15 ms at 40 MHz QSPI, to be measured) plus the packing time. If
// partial windows turn out to work, change only this function (and the render
// mode in display_init).
static void flush_frame(lv_display_t *disp, const uint16_t *frame)
{
    const lv_display_rotation_t rotation = lv_display_get_rotation(disp);
    int next = 0;
    for (int y = 0; y < BOARD_LCD_V_RES; y += BOARD_LCD_STRIP_ROWS) {
        const int rows = LV_MIN(BOARD_LCD_STRIP_ROWS, BOARD_LCD_V_RES - y);
        if (xSemaphoreTake(s_strip_free, pdMS_TO_TICKS(STRIP_TIMEOUT_MS)) != pdTRUE) {
            // The buffer may still belong to a hung DMA: never reuse it.
            ESP_LOGE(TAG, "LCD transfer timed out at row %d", y);
            abort();
        }
        uint16_t *strip = s_strip[next];
        next = (next + 1) % STRIP_BUFFERS;
        frame_pack_strip(frame, rotation, y, rows, strip, true);
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, y, BOARD_LCD_H_RES, y + rows, strip));
    }
    // Wait until every strip is out, so a returned flush means the panel has the frame.
    for (int i = 0; i < STRIP_BUFFERS; i++) {
        if (xSemaphoreTake(s_strip_free, pdMS_TO_TICKS(STRIP_TIMEOUT_MS)) != pdTRUE) {
            ESP_LOGE(TAG, "LCD transfer timed out at the end of the frame");
            abort();
        }
    }
    for (int i = 0; i < STRIP_BUFFERS; i++) {
        xSemaphoreGive(s_strip_free);
    }
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    (void)area;   // DIRECT mode: the buffer is always the whole frame
    if (!lv_display_flush_is_last(disp)) {
        lv_display_flush_ready(disp);   // more areas of this refresh to draw first
        return;
    }
    flush_frame(disp, (const uint16_t *)px_map);
    lv_display_flush_ready(disp);
}

void display_flush_now(void)
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(s_disp);
}

void display_show_first_frame(int percent)
{
    lvgl_port_lock(0);
    display_flush_now();
    lvgl_port_unlock();
    // The flush returns when the last strip has left the chip; the panel then
    // still scans the frame out and the pixels settle. Without this wait the old
    // content showed over part of the screen when the light came on.
    vTaskDelay(pdMS_TO_TICKS(PANEL_SETTLE_MS));
    display_set_brightness(percent);
}

void display_set_rotation(lv_display_rotation_t rotation)
{
    lvgl_port_lock(0);
    lv_display_set_rotation(s_disp, rotation);
    lvgl_port_unlock();
}

// ---- Touch ----

// The AXS15231B reports touches through a vendor read: send this 11-byte
// command, then read 14 bytes (Waveshare's BSP). The registry driver
// (esp_lcd_touch_new_i2c_axs15231b) keeps the last point when the finger lifts,
// which would leave LVGL with a stuck press, so this reads it directly.
//
// The decisions (garbled reads, shifted frames, the release limit, the two
// fingers) are in slate_touch; docs/hardware.md "Touch reads" has the
// measurements. In short: the controller garbles a read now and then while a
// finger is held (often while a frame goes out, and 30 % of the time while the
// power task polls the key on the same bus), most often by dropping the first
// bytes of the frame.
//
// One read serves two LVGL pointer devices, one per finger (id 0 and 1). The
// devices are in event mode: an lv_timer reads the controller once, stores the
// two fingers, and calls lv_indev_read() for each device in turn, which only
// hands LVGL the stored point (touch_read_cb). So there is one I2C transfer
// per period, no nested processing, and the same latency as a timer-mode
// device. LVGL still resumes a pressed device's own read timer in event mode;
// that timer is set to a very long period (the reads come from ours every
// 16 ms), so it never fires while a finger is down.
static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    const int finger = (int)(intptr_t)lv_indev_get_user_data(indev);
    const slate_touch_state_t *st = &s_touch_result.finger[finger];
    data->point.x = st->x;   // native portrait coordinates; LVGL rotates them
    data->point.y = st->y;
    data->state = st->pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void touch_timer_cb(lv_timer_t *timer)
{
    static const uint8_t command[11] = { 0xb5, 0xab, 0xa5, 0x5a, 0, 0, 0, 0x0e, 0, 0, 0 };
    uint8_t buf[14] = { 0 };
    const esp_err_t err = i2c_master_transmit_receive(s_touch_dev, command, sizeof(command), buf, sizeof(buf),
                                                      TOUCH_I2C_TIMEOUT_MS);
    s_touch_result = slate_touch_feed(&s_touch, buf, sizeof(buf), err == ESP_OK);
    const bool pressed = slate_touch_any_pressed(&s_touch_result);
    s_touch_active = pressed;
    const uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
    if (pressed) {
        s_last_touch_ms = now;
    }
    // Fast while touched and for a few seconds after, slow when idle. A pressed
    // read switches back to fast on this very read.
    const uint32_t period = slate_touch_poll_next(&s_touch_poll, pressed, now);
    if (period != s_touch_period_ms) {
        s_touch_period_ms = period;
        lv_timer_set_period(timer, period);
    }
    for (int i = 0; i < DISPLAY_TOUCH_COUNT; i++) {
        lv_indev_read(s_indev[i]);
    }
}

bool display_touch_active(void) { return s_touch_active; }

uint32_t display_last_touch_ms(void) { return s_last_touch_ms; }

static void touch_init(lv_display_t *disp, lv_indev_t *indev_out[DISPLAY_TOUCH_COUNT])
{
    const i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BOARD_I2C_ADDR_TOUCH,
        .scl_speed_hz = BOARD_I2C_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(s_i2c, &dev, &s_touch_dev));
    slate_touch_init(&s_touch, BOARD_LCD_H_RES, BOARD_LCD_V_RES);
    slate_touch_poll_init(&s_touch_poll, (uint32_t)(esp_timer_get_time() / 1000));

    // No interrupt line reaches the ESP32 (docs/hardware.md): LVGL polls this.
    for (int i = 0; i < DISPLAY_TOUCH_COUNT; i++) {
        lv_indev_t *indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, touch_read_cb);
        lv_indev_set_user_data(indev, (void *)(intptr_t)i);
        lv_indev_set_display(indev, disp);
        lv_indev_set_mode(indev, LV_INDEV_MODE_EVENT);
        lv_timer_set_period(lv_indev_get_read_timer(indev), TOUCH_OWN_TIMER_MS);
        s_indev[i] = indev;
        indev_out[i] = indev;
    }
    s_touch_period_ms = SLATE_TOUCH_POLL_FAST_MS;
    lv_timer_create(touch_timer_cb, s_touch_period_ms, NULL);   // reads the controller, then both indevs
}

// ---- LVGL ----

// LVGL reads time from the microsecond timer, so the port's periodic tick
// timer is not needed (its period is set very long below).
static uint32_t tick_get_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void display_init(lv_indev_t *touch[DISPLAY_TOUCH_COUNT])
{
    backlight_init();
    i2c_init();
    expander_init();
    panel_init();

    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    // The port's tick is unused (see tick_get_ms); a long period keeps its
    // esp_timer from waking the chip every second.
    port_cfg.timer_period_ms = 60 * 1000;
    port_cfg.task_max_sleep_ms = 2000;
    port_cfg.task_stack = 8192;
    ESP_ERROR_CHECK(lvgl_port_init(&port_cfg));
    lv_tick_set_cb(tick_get_ms);

    lvgl_port_lock(0);
    s_disp = lv_display_create(BOARD_LCD_H_RES, BOARD_LCD_V_RES);
    assert(s_disp);
    lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565);
    // One full frame in PSRAM; it is never handed to DMA (flush_frame copies it
    // into internal strips), so the cache needs no special care.
    void *frame = heap_caps_aligned_alloc(64, FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    assert(frame);
    // Not FULL: that mode redraws the whole screen for any change (about 90 ms
    // with the turned panels, measured on the first board), which starved touch.
    lv_display_set_buffers(s_disp, frame, NULL, FRAME_BYTES, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(s_disp, flush_cb);
    // Nothing but black until the app's own first screen: the frame buffer is
    // black, and so is LVGL's default screen (the theme's is light, and the LVGL
    // task may draw it as soon as the lock is released). The panel already
    // holds a black frame (panel_send_black).
    memset(frame, 0, FRAME_BYTES);
    lv_obj_t *first = lv_display_get_screen_active(s_disp);
    lv_obj_set_style_bg_color(first, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(first, LV_OPA_COVER, 0);
    touch_init(s_disp, touch);
    lvgl_port_unlock();

    ESP_LOGI(TAG, "AXS15231B %dx%d QSPI at %d MHz, full frame in PSRAM, %d x %d-row DMA strips",
             BOARD_LCD_H_RES, BOARD_LCD_V_RES, BOARD_LCD_PCLK_HZ / 1000000, STRIP_BUFFERS,
             BOARD_LCD_STRIP_ROWS);
}
