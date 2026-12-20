# Architecture

## The rule

All logic that does not touch hardware lives in `components/slate_core` and is
unit-tested on the host (`tools/test.sh`, 95% line coverage gate). Code that
talks to the chip, display, touch controller or flash stays thin glue around
it. If a decision can be made in `slate_core`, make it there.

`slate_core` is pure C99. It never includes ESP-IDF headers, allocates no
memory, and takes time as a parameter (milliseconds in a `uint32_t`, with
wraparound handled) instead of reading a clock. Every public symbol starts with
`slate_` (macros with `SLATE_`). It builds as an ESP-IDF component or as a plain
library for the host tests.

The target is the Waveshare ESP32-S3-Touch-LCD-3.5B (see `hardware.md`). The
app that drives it, with LVGL 9.6, is in `main/`.

## Modules

| Module | What it does |
| --- | --- |
| `slate_game` | Running game for 1 to 4 players: one damage counter per player, 0 to 99, starting at 0. No life, poison or elimination. Adjust returns the delta actually applied after clamping. |
| `slate_player` | Player profile: name (16 bytes of printable ASCII), up to 3 aspect icons in pick order (toggle, count and rank helpers for the player card), background and text colors. Display name falls back to the seat default (Rey, Kylo Ren, Osha, Darth Sidious). Default profiles per seat: names, icons and colors (blue, green text, yellow text, red). |
| `slate_layout` | Fixed layouts in the spec's logical screen coordinates (480 x 320 landscape for 1, 3 and 4 players, 320 x 480 portrait for 2): panel rectangles with rotation 0 or 180, the hub or the 1P menu button, seams, and the empty seat for 3 players (the 4P board with the far-right seat unused). Seats run near-left, near-right, far-left, far-right (2P: near, far; with the 2P facing setting "Same way" P2's panel is rotation 0 and its frame has the hub at the bottom, so the damage area ends at `area_bottom`). Hit testing, the hub-hold opener (always a near seat, by the side of the hub's center), conversion of a screen point into a player's own frame, and counter placement (icon side, name, running change and damage area) computed from the hub rectangle. Name fitting (size big / middle / 17 / 13 / cut, room, 2P move below the hub, touch target) from widths the UI measures. |
| `slate_gesture` | Touch state machine with two events, both at the press point: a tap (released before the long-press time) and a single long press. Movement is ignored. A lost-release timeout ends a stuck press. |
| `slate_power_key` | Power key state machine fed debounced-by-two samples of the key level: a short press (released before 0.5 s), a hold with progress (0.5 s to 2 s), a cancel (released in between), then HOLD_DONE at 2 s and RELEASED_AFTER_DONE once the key is up. Presses and releases are timed from their first sample; a key already down at the first sample is ignored until released. Also picks the next poll delay: 50 ms idle, 20 ms once a sample differs or a press is in progress, 100 ms while a finger is down. |
| `slate_auto_off` | Tells when the board has been idle long enough to switch itself off: activity times in, a once-a-second check with the setting and whether the timer runs. Inhibited, disabled and changed settings restart the idle time; a time slightly newer than now is not idle. |
| `slate_charge_mode` | Charging mode (the charging screen when USB switched the board on): the start decision from the power-on reset, the PMIC's power-on source, VBUS and the battery (any doubt starts the game), and a state machine fed the key (via `slate_power_key`; START on a confirmed press) and VBUS samples (POWER_OFF after 2 unplugged reads in a row, retried every 3 s; START again if VBUS comes back; failed reads never count as unplugged). Also picks the wording: charging, charged (100 %), plugged in. It also decides the switch-off side: with USB and a good battery the board restarts into charging mode (a one-shot request) instead of powering off, and a requested restart that finds USB gone powers off. The glue is `main/charge_mode.c`. |
| `slate_touch` | Decides which fingers are down from each AXS15231B touch read: two fingers followed by id (0 and 1, not slot). An explicit lift releases that finger at once, garbled reads keep a held press (6 in a row release it) and never start one, the point after a garbled read is skipped, and frames missing their first 1 or 2 bytes are recognized while a finger is held (contact or lift, matched by id, in range, within 20 px of the last point). A second point counts only with a valid, different id and a sane position (the controller sometimes sends a bogus one); a held finger missing from 2 clean reads in a row is released. Also picks the next touch poll period: 16 ms while any finger is pressed and for 5 s after, then 33 ms. |
| `slate_counting` | Turns a gesture (in the player's frame) into a damage delta for the left/right (default) or bottom/top counting mode: a tap is ±1, a long press ±5 once, by the half where the finger went down. |
| `slate_history` | Ring buffer of 200 changes (player, delta, new total, game time), with combining of quick bursts. Versioned, CRC-protected save format. |
| `slate_settings` | Global settings (brightness, auto-off, battery display, names on/off, timer length and on/off, last player count) plus one preset per player count (counting mode and four player profiles). Step helpers (auto-off steps the whole enabled + minutes setting through Off, 5, 15, 30, 60, 90 and rolls over; older saved values still load and step to the next choice; the timer length steps 5 to 90 and rolls over, a saved 95 loads as 90) and a versioned, CRC-protected save format. |
| `slate_state_codec` | Versioned, CRC-protected save format for the running game, plus the shared CRC-32 and result codes. |
| `slate_timer` | Game timer: countdown, overtime, display text (`MM:SS`, `+MM:SS`), saved form, and the Reset card's timer line (Reset game itself leaves the timer alone). |
| `slate_save_policy` | Decides when to write to flash (idle delay, maximum delay). |
| `slate_battery` | Battery voltage to a smoothed percent. Unused fallback: the firmware reads the PMIC's fuel gauge. The divider and curve are unverified. |
| `slate_color` | Player color presets, the 27-swatch custom grid, RGB565 conversion and snapping, readable text color. |
| `slate_number` | Whether a number reads differently when rotated 180 degrees, and the geometry of the line drawn under such a number (thickness, gap, width, placement). |

## The app (`main/`)

| Files | What they do |
| --- | --- |
| `main.c`, `board.h`, `orientation.h` | Startup order, pins, and which way the board faces |
| `display.c`, `frame_pack.c` | Panel, touch, backlight and LVGL; rotates and sends each frame |
| `power.c`, `pmic.c`, `battery.c`, `charge_mode.c`, `power_stats.c` | PWR key, light sleep, switching off, battery reading, the charging screen, sleep statistics (development only) |
| `counter.c`, `storage.c` | The running game, timer and settings, and saving them to flash in the background |
| `ui.c`, `ui_counter.c`, `ui_hub.c`, `ui_ring.c`, `ui_text.c` | The boards, hub, ring menu and name fitting |
| `ui_card*.c` | The cards (Reset, Game setup, Player, Timer, History, Settings, keyboard, custom color) |
| `ui_boot.c`, `ui_power_screens.c`, `logo.c` | Boot, power-off and charging screens, and the mark |
| `fonts/`, `images/` | Generated by `tools/gen_fonts.sh` and `tools/gen_images.py` |

`bootloader_components/backlight_off` keeps the backlight dark while the board
starts. `tools/screenshots.sh` builds the same UI files for your computer with
the hardware stubbed out.

The website and browser installer are in `site/` (see `website.md`).

## Coordinates

`slate_core` works in the spec's logical screen: 480 x 320 landscape for 1, 3
and 4 players and 320 x 480 portrait for 2 players. The UI rotates the whole
display for landscape boards, so no module here knows about the physical
orientation. Panels are rotated 0 or 180 degrees only; no panel, card or menu is
drawn at 90 degrees. Three players use the 4-player board with the far-right
seat empty (black, not a player and not a counting target).

## How the touch pieces fit together

1. The app calls `slate_layout_compute` for the player count.
2. On a touch, `slate_layout_hit` finds the player (it returns -1 for the hub or
   menu button, the seams and the empty seat); `slate_layout_to_local` converts
   the point into that player's frame. To find who opened the ring menu, use
   `slate_layout_hub_opener` on the hold's start point.
3. Each finger (touch device 0 or 1) has a `slate_gesture_t` fed the local
   coordinates of the panel it went down on, and the app calls
   `slate_gesture_poll` regularly so the long press fires while the finger is
   still. One I2C read per period feeds both fingers (`display.c`: one timer
   reads, then `lv_indev_read` on two event-mode devices). Code with press state
   of its own (hub, ring) follows the finger that started the press.
4. `slate_counting_delta` maps the event to a damage delta,
   `slate_game_adjust` applies it (clamped to 0..99), and `slate_history_record`
   logs the applied delta.
5. To draw a panel, `slate_layout_panel_placement` gives the icon stack and its
   side, the name, the running change and the damage area in the player's frame.

## Saved data

Saved blobs start with a four-byte magic, a version byte and end with a CRC-32.
Released layouts never change: a new layout gets a new version, and decoding
keeps accepting the old ones (settings: version 4 adds the 2P facing byte,
version 3 the Names flag; versions 3 and 2 still load). Decoders leave their
output untouched on any error, so the caller falls back to defaults.

## Tests

Each module has a `test/host/test_<module>.c` (Unity). The CMake file picks up
every `test_*.c` automatically, so a new module only adds a file. Builds use
`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror` and run under
AddressSanitizer and UndefinedBehaviorSanitizer.
