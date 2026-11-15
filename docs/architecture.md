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

The target chip, display and touch controller are not decided yet, so there is
no app code in this repository yet.

## Modules

| Module | What it does |
| --- | --- |
| `slate_game` | Running game for 1 to 4 players: life (-999 to 9999), poison (0 to 99), commander damage received from each other player (0 to 99, also costs the same life). Elimination rules: life 0 or below, 10 poison, or 21 commander damage from one player. Adjust functions return the delta actually applied after clamping. |
| `slate_player` | Player profile: name (12 bytes of printable ASCII), one of 6 icons, color. Name editing helpers for an on-screen keyboard, display name ("P1".."P4" when empty), defaults. |
| `slate_layout` | Panel rectangle and rotation for each player on any screen size, with two 3-player variants. Hit testing and conversion of a screen point into a player's own rotated frame. |
| `slate_gesture` | Touch state machine: tap, long press, repeat, drag steps and swipe, with a lost-release timeout. |
| `slate_counting` | Turns a gesture (in the player's frame) into a life delta for the up/down or left/right counting mode. |
| `slate_history` | Ring buffer of 200 changes (life, poison, commander damage with its source), with combining of quick bursts and a game-time stamp. Versioned, CRC-protected save format. |
| `slate_settings` | Global settings plus one preset per player count (starting life, counting mode, four player profiles). Step helpers and a versioned, CRC-protected save format. |
| `slate_state_codec` | Versioned, CRC-protected save format for the running game, plus the shared CRC-32 and result codes. |
| `slate_timer` | Game timer: countdown, overtime, display text, saved form. |
| `slate_save_policy` | Decides when to write to flash (idle delay, maximum delay). |
| `slate_battery` | Battery voltage to a smoothed percent. The divider and curve are placeholders until the hardware is measured. |
| `slate_color` | Color presets, hue/tint picker model, readable text color. |
| `slate_number` | Whether a number reads differently when rotated 180 degrees. |

## How the touch pieces fit together

1. The app computes a `slate_layout_t` for the screen size and player count.
2. On a touch, `slate_layout_hit` finds the player; `slate_layout_to_local`
   converts the point into that player's frame.
3. Each player has a `slate_gesture_t` fed local coordinates, and the app
   calls `slate_gesture_poll` regularly so holds and repeats fire.
4. `slate_counting_delta` maps the event to a life delta, `slate_game_adjust`
   applies it, and `slate_history_record` logs the applied delta.

## Saved data

Saved blobs start with a four-byte magic, a version byte and end with a CRC-32.
Released layouts never change: a new layout gets a new version, and decoding
keeps accepting the old ones. Decoders leave their output untouched on any
error, so the caller falls back to defaults.

## Tests

Each module has a `test/host/test_<module>.c` (Unity). The CMake file picks up
every `test_*.c` automatically, so a new module only adds a file. Builds use
`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror` and run under
AddressSanitizer and UndefinedBehaviorSanitizer.
