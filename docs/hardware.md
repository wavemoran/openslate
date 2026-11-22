# Hardware

OpenSlate targets the **Waveshare ESP32-S3-Touch-LCD-3.5B** (SKU 31137, the
standard version without a case) in a 3D-printed case with an internal LiPo.

Sources: Waveshare's [product page](https://www.waveshare.com/esp32-s3-touch-lcd-3.5b.htm?sku=31137),
[documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5B), the V2
schematic and the BSP in Waveshare's
[example repository](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5B)
(`examples/factory/components/esp32_s3_touch_lcd_3_5b`). Values marked
*unverified* come from those sources and still need checking on a real board.

## Summary

| Part | What it is |
|---|---|
| SoC | ESP32-S3 (dual-core LX7, 240 MHz), 16 MB flash, 8 MB octal PSRAM (`CONFIG_SPIRAM_MODE_OCT`, 80 MHz) |
| Display | 3.5" IPS, 320×480 portrait native, **AXS15231B** controller over **QSPI** (SPI2), 40 MHz pixel clock in Waveshare's example, PWM backlight |
| Touch | Capacitive, in the same **AXS15231B**, I2C address `0x3B` on the shared bus |
| PMIC | **AXP2101**: charger, fuel gauge (battery voltage and percent), power key, rails |
| IO expander | **TCA9554** at address `0x20` (A0..A2 low) |
| Other | QMI8658 IMU, PCF85063 RTC, ES8311 audio codec with speaker socket and microphone, microSD (1-bit SDMMC), DVP camera connector |
| USB | USB-C on the ESP32-S3's native USB (USB-Serial-JTAG), so the browser installer approach from OpenPuck applies (*unverified*: check that it enumerates as a USB-Serial-JTAG device) |
| Battery | MX1.25 2-pin socket (BAT) on the back, charged by the AXP2101. The build uses a 603450 1200 mAh LiPo. Check polarity before plugging in; see the BOM. |

## Pin map

| Function | GPIO |
|---|---|
| I2C SDA / SCL (shared: AXP2101, TCA9554, touch, RTC, IMU, codec, camera SCCB) | 8 / 7, 400 kHz |
| LCD QSPI CS | 12 |
| LCD QSPI SCLK | 5 |
| LCD QSPI D0..D3 | 1, 2, 3, 4 |
| LCD backlight (LEDC PWM) | 6 |
| BOOT button (active low) | 0 |
| microSD CLK / CMD / D0 | 11 / 10 / 9 |
| I2S MCLK / BCLK / LRCK / DOUT / DIN | 44 / 13 / 15 / 16 / 14 |
| Camera | 38, 41, 17, 18, 45, 47, 48, 46, 42, 40, 39, 21 |

### TCA9554 expander pins (EXIO)

| EXIO | Net | Direction |
|---|---|---|
| 0 | CAM_PWDN | out |
| 1 | LCD_RST (also resets touch) | out; pulse low 100 ms at start |
| 2 | TP_INT (touch interrupt) | in |
| 3 | SD_CS | out |
| 4 | RTC_INT | in |
| 5 | AXP_IRQ | in |
| 6 | SYS_OUT: power key state, inverted by a transistor, **high while pressed** | in |
| 7 | PA_CTRL (speaker amplifier enable) | out |

## Things that shape the firmware

- **No touch interrupt reaches the ESP32.** The touch controller's INT goes to
  the expander (EXIO2), and the expander's own INT pin is only pulled up; it
  isn't wired to any GPIO. The same is true for the power key (EXIO6) and the
  PMIC interrupt (EXIO5). So the firmware **polls touch over I2C**, and light
  sleep can't wake on a touch: it can only wake on a timer or GPIO0 (BOOT).
  Plan for a fast poll while active (about 60 Hz) and a slow poll while idle
  (about 10–20 Hz) with light sleep in between, and measure the current at each
  rate. Reading EXIO2 doesn't save anything: it's an I2C read too.
- **The power key belongs to the AXP2101.** The side button K3 drives the
  AXP2101's PWRON pin, so power on and hard power off (long press) are handled
  by the PMIC itself, and the firmware can turn the system off through the
  PMIC. A short press is visible on EXIO6 or in the AXP2101's IRQ status
  registers, so it can still be "back" as on OpenPuck.
- **Battery data comes from the AXP2101** (voltage and fuel gauge over I2C),
  not from an ADC divider. `slate_battery`'s divider and curve placeholders
  can be replaced by the PMIC's readings, with smoothing kept.
- **Display rotation:** the panel is portrait (320×480). The firmware draws in
  native portrait coordinates and rotates per panel (`slate_layout`), so no
  global rotation (and its cost on a QSPI panel) is needed even for landscape
  seating.
- **Multi-touch is unverified.** Waveshare's driver reports one point. If the
  AXS15231B only reports one touch, two players tapping at the same moment
  will interfere. Test this early: it decides whether simultaneous counting in
  3P and 4P works.
- **Unused parts to keep off:** camera (hold CAM_PWDN high), speaker
  amplifier (PA_CTRL low), codec, IMU and SD card, unless a feature needs
  them. Measure the idle current with each one off.

## Case and orientation

The case (`waveshare_3.5b_case.scad`, 96.6 × 65.2 × 20.1 mm) puts the three
side buttons on one long edge and the USB-C opening on a short end. In play:

| Players | How the board sits | Seats |
|---|---|---|
| 1, 3, 4 | Landscape, long side toward the player(s) | Along the long edges |
| 2 | Portrait | One at each short end |

Which long edge counts as "near" in 1P is decided once the board is in hand
(*unverified*).
