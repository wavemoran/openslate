# Hardware

OpenSlate targets the **Waveshare ESP32-S3-Touch-LCD-3.5B** (SKU 31137, the
standard version without a case) in a 3D-printed case with an internal
LiPo. The case files and assembly steps are in
[case/](../case/README.md).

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
| Battery | MX1.25 2-pin socket (BAT) on the back, charged by the AXP2101. The build uses a 603450 1200 mAh LiPo. **Check the polarity before plugging in**; connectors are not wired the same way by every seller. |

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
  The firmware polls fast while active and slow while idle, with light sleep
  in between (see "Power plan" below). Reading EXIO2 doesn't save anything:
  it's an I2C read too.
- **The power key belongs to the AXP2101.** The side button K3 drives the
  AXP2101's PWRON pin, so power on and hard power off (long press) are handled
  by the PMIC itself, and the firmware can turn the system off through the
  PMIC. A short press is visible on EXIO6 or in the AXP2101's IRQ status
  registers; the firmware reads EXIO6 and uses it as "back", as on OpenPuck.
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
- **Two fingers (verified 2026-12-19).** Waveshare's driver reports one point,
  but the vendor read has room for two, with stable ids 0 and 1 (see "Touch
  reads"). Three or more fingers were not tested.
- **Unused parts:** the firmware holds the camera powered down (CAM_PWDN
  high), the speaker amplifier off (PA_CTRL low) and the SD card deselected.
  The codec, IMU and RTC are left alone. Their idle current is not measured.

## Case and orientation

The case (96.6 × 65.2 × 20.1 mm) puts the three
side buttons on one long edge and the USB-C opening on a short end. In play:

| Players | How the board sits | Seats |
|---|---|---|
| 1, 3, 4 | Landscape, long side toward the player(s) | Along the long edges |
| 2 | Portrait | One at each short end |

With the USB-C opening on the player's left, the side buttons (PWR leftmost,
then RESET and BOOT) are on the near long edge. `BOARD_LANDSCAPE_ROTATION`
(`LV_DISPLAY_ROTATION_90`) is upright for the near edge, and the power-off
screen faces the same way (`BOARD_POWER_EDGE_ROTATION`). Verified on the first
board.

## Measured on the first board (2026-11-30)

- **Chip:** ESP32-S3 (QFN56) rev v0.2, 16 MB flash, 8 MB octal PSRAM, matching
  the build. The stock firmware was backed up first.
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
  - 2026-12-19, two fingers (raw 14-byte reads): the read is `00 NN`, then up
    to two 6-byte points, NN = 1 or 2. A point is `EX XX IY YY tt tt`: event in
    the top 2 bits of `E`, x 12 bit, finger id in the high nibble of byte 2
    (`I`), y 12 bit, the last 2 bytes are not used. Ids are stable: 0 and 1.
    The two fingers are followed by id, not by slot:
    - Held: `00 02 81 03 01 bd 16 17 01 13 10 1b 17 18` (id 0 contact at
      (259, 445), id 1 down at (275, 27)), then id 1 as `81 ...`.
    - First lifts, second stays: `00 02 40 fa 01 35 47 48 80 f5 10 2a 48 49`,
      then id 1 alone in the FIRST slot: `00 01 80 fa 11 29 32 33 ff ...`, and
      its lift `00 01 40 fe 11 2f 67 68 ff ...`.
    - Second finger taps while the first is held: id 1 down, contact, then
      `... 41 02 10 2a 3e 3f` (lift), then `00 01 81 0a 01 bf 3f 40 ff ...`.
    - Both down or both lifting in the same read are normal.
    - Shifted frames with two fingers are common
      (`81 06 01 b7 3b 3c 81 0f 10 21 3c 3d f2 0c`).
    - Frames that restart in the middle give a bogus second point, for example
      `00 02 81 00 00 33 00 02 81 00 00 33 1e 1f` and
      `00 02 81 02 00 00 02 81 02 00 21 1b 1c 81`. Their ids were 8, 6, 2, 3,
      b, c, or the first point's own id (also with another event). Also
      `00 01 00 fe 00 3c 26 27 ff ff 00 00 02 80`.
    - A finger's lift is sometimes lost: with two fingers, id 0 lifts and later
      reads just don't list id 1.
    - Rules in `slate_touch`: a second point counts only with id 0 or 1, not
      the first point's id, in range, and not at the first point's position. A
      bad second point never creates or moves a press and does not spoil the
      first. A held finger missing from 2 clean reads in a row is released.
      Shifted frames keep or lift each finger they list, by id. A lone finger
      with id 1 works like one with id 0.
    - Three or more fingers were not tested: the read has room for two points,
      and the firmware follows two.
  - Polling the PWR key over the same I2C bus every 20 ms garbles touch reads
    (2026-12-19, finger held): 187 of 630 reads garbled (30 %) with the poll
    on, 16 of 509 (3 %) with it off. No I2C errors. So the power task polls
    the key every 100 ms while a finger is down and the key is up
    (`display_touch_active()`). Held fingers are always polled at 16 ms, so
    the 6-read limit above stays valid with the slower idle touch poll.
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
- **Plugging in while off (2026-12-19):** the board powers on by itself.
  Holding PWR while plugged in switches it off and it stays off. The red LED is
  only a power light (on when the board is on).
- **Charging mode (verified 2026-12-19).** The firmware shows the charging
  screen when USB switched the board on. Plugging in while off shows it (seen:
  "100% charged"), PWR starts the game, unplugging switches the board off, and
  a start with PWR goes straight to the game, on battery and on USB.
  - So after plugging in, the reset reason is `ESP_RST_POWERON` and AXP2101
    register `0x20` (power-on source) has bit 2 (VBUS inserted) set and bit 0
    (PWR key) clear.
  - Not checked: whether `0x20` stays latched over the RST button. The firmware
    only reads it after a power-on reset, so a flash or a software restart
    starts the game. Any read that fails or looks wrong also starts the game.
  - Never written: the charger registers. The power-off is the same write as
    for the key (`0x10` bit 0), made after two VBUS reads in a row without USB;
    if the board is still on 3 s later it tries again.
- **Switching off while plugged in (verified 2026-12-19, hold and auto-off).**
  After the save and the dark screen, with USB and the battery good, the
  power-off paths (hold, auto-off) do not write the PMIC. They leave a one-shot
  request in RTC_NOINIT memory and call `esp_restart()`; the next start shows
  the charging screen. On battery, or if the battery read fails, the board
  switches off for real as before.
  - The request counts only with reset reason `ESP_RST_SW` plus a magic pair,
    and is cleared first thing in every start: flashing, a crash or a loop
    cannot repeat it. The start then needs the PMIC id, VBUS good and a
    valid battery, not register `0x20`. If USB was pulled meanwhile it switches
    off (and starts the game only if that write fails).
  - During the restart (about a second) the backlight pin (GPIO6) leaves the
    PWM and floats. A floating GPIO6 lights the backlight: the owner saw a
    bright flash there (2026-12-19), and also at every power-on before the boot
    logo.
  - The earlier fact above (holding PWR while plugged in switches off and it
    stays off) is the behavior before this change.
- **Backlight flash (fixed, verified 2026-12-19).** A floating GPIO6 lights the backlight, and
  stale panel content shows when it does. The owner saw a bright flash at every
  power-on before the boot logo and before the charging screen.
  - Fix 1, tried on the board: the bootloader hook
    (`bootloader_components/backlight_off`, five register writes before
    anything else in the second stage bootloader) and, before `esp_restart()`,
    `display_backlight_hold_off` (PWM stopped, GPIO6 low as a plain output, pad
    held; `backlight_init` always releases the hold, pin low first, PWM taking
    over at duty 0). It cut the flash to about 2/3 of the screen. The ROM's own
    start (tens of ms) is before the hook and cannot be covered. The bootloader
    changed, so flash it too (a full flash, not just the app); a build
    directory made before the component needs `rm -rf build/bootloader` once.
  - Fix 2, tried on the board, no flash left: the rest was old panel content. The
    panel RAM holds the last picture (or noise) and is shown once the light is
    on, and the first flush returns before the panel has scanned the frame.
    Now `panel_init` sends an all-black frame before the display is turned on;
    `display_init` zeroes the frame buffer and makes LVGL's default screen
    (light by the theme) opaque black, so nothing but black is shown before the
    app's own first screen; and `display_show_first_frame` (boot screen,
    charging screen, recovery from a failed power-off) flushes, waits 60 ms for
    the scan and settling, then sets the brightness. About 100 ms longer
    startup (estimate).
- **Still to check:** the charging screen while the battery is really charging
  (below 100 %), and the current draw.
- **Two players at once (2026-12-19):** 10 of 10 simultaneous taps counted on
  both panels; a hold with taps beside it, the ring with a second finger, quick
  taps and History scrolling all work.
- **Views (verified 2026-12-19, firmware cc68ba7).** The owner confirmed the 1P
  and 2P number, name and icon sizes, the 2P facing option, the battery in the
  3P/4P hub, hidden names, the auto-off and timer rollover, and that Reset game
  leaves the timer running or paused. Settings saved by older firmware loaded.
- **Failed flash connection (2026-12-19, seen once).** esptool reported "No serial
  data received" although the board restarted on request. Cause unknown.
  Switching the board off and reconnecting USB cleared it.

## Power plan

Verified on the first board on battery (2026-12-19): idle, the chip is in light
sleep 94 % of the time (stats build), with no flicker, no lost taps after a
pause, 15 of 15 quick taps, and holds, PWR and power-off working. The current
itself has not been measured. Goal: less battery use with no visible or touch change.
The screen stays at the set brightness (no dimming), every touch counts, and
there is no wake source for touch or key, so everything is polled and the chip
wakes on the RTOS tick for the next poll.

- **Frequency and sleep.** `power_sleep_enable()` runs last in `app_main`:
  `esp_pm_configure` with 240 MHz max (while any task runs), 40 MHz min (idle)
  and automatic light sleep. The sleep code and RTOS idle path are in IRAM
  (`PM_SLP_IRAM_OPT`, `PM_RTOS_IDLE_OPT`), and light sleep is tried after 3 idle
  ticks (`FREERTOS_IDLE_TIME_BEFORE_SLEEP`, 1000 Hz tick). If the configure
  call fails it logs and the app runs without sleep.
- **No light sleep with a USB host attached**
  (`USJ_NO_AUTO_LS_ON_CONNECTION`), so measure on battery alone. Auto-off
  works the same on USB and on battery.
- **Pins kept active in sleep** (`CONFIG_PM_SLP_DISABLE_GPIO` isolates pads
  otherwise): LCD CS (12), SCLK (5), D0-D3 (1-4), I2C SDA (8) and SCL (7), and
  the backlight (6), through `gpio_sleep_sel_dis`. The panel never sees clock
  garbage and the I2C lines stay high. BOOT (GPIO0) is unused and flash/PSRAM
  pins are left to the IDF. The backlight PWM runs from RC_FAST with
  `LEDC_SLEEP_MODE_KEEP_ALIVE`, so it keeps its duty in sleep.
- **Touch poll** (`slate_touch_poll_next`): 16 ms while active and for 5 s
  after the last pressed read, then 33 ms. A pressed read switches back to
  16 ms on that same read. A tap shorter than 33 ms can fall between two idle
  reads; quick, light taps after a pause all counted on the board.
- **Key poll** (`slate_power_key_poll_ms`): 50 ms when idle (key up, nothing
  pending, no finger), 20 ms as soon as a sample differs or a press is in
  progress, 100 ms while a finger is down. A press of 80 ms or more is still
  confirmed: the first sample is at most 50 ms after it began and the second 20
  ms later (unit-tested for every start offset).
- **Other wakeups.** The board's gesture poll timer (20 ms) is paused unless a
  panel is pressed. The display refresh timer pauses itself when nothing is
  drawn. The esp_lvgl_port tick timer is unused (LVGL reads the microsecond
  timer) and set to 60 s. What remains while idle: the touch poll, the key
  poll, the UI's 1 s tick (timer text, battery icon, save policy), the auto-off
  check (1 s) and the PMIC read (10 s).
- **Measuring.** Build with `CONFIG_OPENSLATE_POWER_STATS=y` (Kconfig menu
  "OpenSlate", selects `PM_PROFILING`, off by default): a label at the bottom
  middle shows the light-sleep share over the last 5 s and since boot. Its own
  update redraws the screen, so it lowers the number a little. If many sleeps
  are rejected, raise `FREERTOS_IDLE_TIME_BEFORE_SLEEP`.
- **Still to check:** battery drain over a whole game, at different brightness
  levels.
