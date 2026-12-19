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
| USB | USB-C on the ESP32-S3's native USB (USB-Serial-JTAG), so the browser installer approach from OpenPuck applies (verified: it enumerates as USB-Serial-JTAG) |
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
  not from an ADC divider. The firmware reads the fuel gauge percent (reg
  0xA4), battery present, VBUS good and charging (regs 0x00, 0x01) every 10 s
  on the power task, read-only, and never while a finger is down or the key is
  being pressed (the traffic garbles touch reads). `slate_battery` is an unused
  fallback.
- **Display rotation:** the panel is portrait (320×480) and the AXS15231B has
  no usable hardware rotation. LVGL draws in the layout's logical orientation
  (`lv_display_set_rotation`) into one full frame in PSRAM, and the flush
  rotates it in software while packing DMA strips (`main/display.c`).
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

With the USB-C opening on the player's left, the side buttons (PWR leftmost,
then BOOT and RST) are on the near long edge. `BOARD_LANDSCAPE_ROTATION`
(`LV_DISPLAY_ROTATION_90`) is upright for the near edge, and the power-off
screen faces the same way (`BOARD_POWER_EDGE_ROTATION`). Verified on the first
board.

## Measured on the first board (2026-11-30)

- **Chip:** ESP32-S3 (QFN56) rev v0.2, 16 MB flash, 8 MB octal PSRAM, matching
  the build. The stock Waveshare firmware is backed up outside the repo.
- **Expander:** the esp_io_expander driver refuses levels on input pins, so
  the directions are set first. The TCA9554's latch powers up high, so every
  output is briefly high before it is set.
- **Frame time:** a full 320×480 frame takes 18.6–19.9 ms to send (QSPI,
  20-row internal-DMA strips, packing overlapped). Drawing must stay
  incremental: LVGL's FULL render mode redrew the whole screen for any change,
  about 90 ms a frame with the turned panels, and starved the touch reads.
  DIRECT mode draws only what changed into the same full frame, and that
  frame is sent once the last area is drawn.
- **Touch axes:** correct as configured (native portrait points, rotated by
  LVGL).
- **Touch reads (AXS15231B vendor read, polled every 16 ms):** the decisions
  live in `slate_touch`.
  - A normal read starts `00 01 EX XX YY YY` (point count, then the event in
    the top 2 bits of `EX`: 0 down, 1 lift, 2 contact, and the point). A real
    lift is an explicit lift event (`00 01 40 9f 00 f1`) and releases at once.
  - A held finger now and then gives a garbled read (point count over 2, or
    noise such as `ff ff ff 0b 0c 0c`). It is never a lift, so it keeps the
    press and the last point. It never starts a press.
  - The point right after a garbled read can jump 15 px or more and come
    back, so that one point is not used. (A tap with all rules counts: 15
    quick taps count 15.)
  - 2026-12-19: most garbled reads are a normal frame with its first bytes
    missing, for example `80 9c 00 ed 34 35` (2 missing) and
    `01 80 a6 00 e7 40` (1 missing) for a finger held at (156, 237) and
    (166, 231). While a finger is held, the firmware shifts the frame, and
    accepts it if it is a contact or a lift, in range, and within 20 px of
    the last point on both axes. A contact keeps the press (the point stays
    the last one); a lift releases at once. 3 bytes missing
    (`a6 00 e7 44 45 ff`) leave no event byte and stay garbled.
  - 6 garbled reads in a row (about 100 ms) release the press. That is only
    the fallback for a lost lift. With 3, the garbling below released a held
    finger about once a second.
  - Polling the PWR key over the same I2C bus every 20 ms garbles touch reads
    (2026-12-19, finger held): 187 of 630 reads garbled (30 %) with the poll
    on, 16 of 509 (3 %) with it off. No I2C errors. So the power task polls
    the key every 100 ms while a finger is down and the key is up
    (`display_touch_active()`), and every 20 ms otherwise and as soon as a
    press shows.
- **Touch scatter:** holds aimed at the hub's center from the near side landed
  from its top edge to its middle (about ±10 px), so a hub hold can't tell the
  near and far sides apart. It always faces the near seats.
- **PWR key (2026-12-19, USB and battery both connected):** EXIO6 gives clean
  presses, the AXP2101 answers with id `0x4A` and has its long-press shutoff
  on, and writing bit 0 of register `0x10` after the key is released switches
  the board off even with USB power. PWR switches it on again.
- **PWR key on battery alone (2026-12-19):** switches off, stays off, and PWR
  switches it on again.
- **Battery and charger (2026-12-19, on USB, battery full):** registers read,
  none written.
  - Pack: 3.7 V, 1200 mAh (4.44 Wh), 2 wires, so no temperature sensor.
  - Battery 4154 mV, gauge (`0xA4`) 100 %, charger state 4 (done), so the
    status bits and the gauge work.
  - Charger: 200 mA (`0x62` = `08`) to 4.2 V (`0x64` = `03`), precharge 125 mA
    (`0x61` = `05`), stops at 125 mA (`0x63` = `15`). USB input limit 1.5 A
    (`0x16` = `04`). Gauge and charging are enabled (`0x18` = `0A`).
  - The temperature sensor input is ignored (`0x50` = `12`), so a pack without
    a sensor charges, but nothing stops charging when the pack is hot or cold.
  - Waveshare's factory code sets other values (4.1 V, precharge 50 mA, stop at
    25 mA), so these look like the chip's own defaults. The firmware
    sets none of them.
- **Gauge on battery (2026-12-19):** the percent slowly drops, as it should.
- **Still to check:** the gauge while charging, multi-touch, charging while
  off, light sleep and current draw.
