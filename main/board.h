// Pin map and hardware constants for the Waveshare ESP32-S3-Touch-LCD-3.5B
// (SKU 31137). See docs/hardware.md for the sources; values marked
// "unverified" still need checking on a real board.
#pragma once

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "orientation.h"

// ---- Shared I2C bus: AXP2101, TCA9554, touch, RTC, IMU, codec, camera SCCB ----
#define BOARD_I2C_PORT              I2C_NUM_0
#define BOARD_PIN_I2C_SDA           GPIO_NUM_8
#define BOARD_PIN_I2C_SCL           GPIO_NUM_7
#define BOARD_I2C_FREQ_HZ           400000
#define BOARD_I2C_ADDR_TCA9554      0x20   // A0..A2 low
#define BOARD_I2C_ADDR_TOUCH        0x3B   // the AXS15231B's touch part
#define BOARD_I2C_ADDR_AXP2101      0x34   // the PMIC: charger, fuel gauge, power key

// ---- TCA9554 expander (EXIO pin numbers; masks are 1 << n) ----
#define BOARD_EXIO_CAM_PWDN         0      // out: keep high (camera powered down)
#define BOARD_EXIO_LCD_RST          1      // out: LCD reset, also resets touch; pulse low at start
#define BOARD_EXIO_TP_INT           2      // in: touch interrupt (not wired to the ESP32)
#define BOARD_EXIO_SD_CS            3      // out: SD chip select (keep high, card unused)
#define BOARD_EXIO_RTC_INT          4      // in
#define BOARD_EXIO_AXP_IRQ          5      // in
#define BOARD_EXIO_POWER_KEY        6      // in: high while the power key is pressed (inverted by a transistor)
#define BOARD_EXIO_PA_CTRL          7      // out: speaker amplifier enable (keep low)
#define BOARD_LCD_RESET_LOW_MS      100    // as in Waveshare's BSP
#define BOARD_LCD_RESET_RECOVER_MS  200

// ---- Display: AXS15231B over QSPI (SPI2), 320x480 native portrait ----
#define BOARD_LCD_SPI_HOST          SPI2_HOST
#define BOARD_PIN_LCD_CS            GPIO_NUM_12
#define BOARD_PIN_LCD_SCLK          GPIO_NUM_5
#define BOARD_PIN_LCD_D0            GPIO_NUM_1
#define BOARD_PIN_LCD_D1            GPIO_NUM_2
#define BOARD_PIN_LCD_D2            GPIO_NUM_3
#define BOARD_PIN_LCD_D3            GPIO_NUM_4
#define BOARD_PIN_LCD_RST           GPIO_NUM_NC   // reset is EXIO1
#define BOARD_LCD_H_RES             320
#define BOARD_LCD_V_RES             480
// Waveshare's example runs 50 MHz; docs/hardware.md says 40 MHz. Start lower.
#define BOARD_LCD_PCLK_HZ           (40 * 1000 * 1000)
// The panel takes its frame from row 0 on (see display.c). Frames are sent in
// strips of this many rows through internal DMA RAM: 320 * 20 * 2 = 12.8 KB each.
#define BOARD_LCD_STRIP_ROWS        20

// BOARD_LANDSCAPE_ROTATION (which way the board turns for landscape) is in orientation.h.

// ---- Backlight: LEDC PWM, active high ----
#define BOARD_PIN_BACKLIGHT         GPIO_NUM_6
#define BOARD_BACKLIGHT_FREQ_HZ     5000

// ---- Buttons ----
#define BOARD_PIN_BOOT_BUTTON       GPIO_NUM_0   // active low

// ---- Not used yet ----
// microSD (1-bit SDMMC): CLK 11, CMD 10, D0 9. I2S: MCLK 44, BCLK 13, LRCK 15,
// DOUT 16, DIN 14. Camera: 38, 41, 17, 18, 45, 47, 48, 46, 42, 40, 39, 21.
// AXP2101 PMIC at I2C 0x34 (charger, fuel gauge, power key).
