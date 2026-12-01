# OpenSlate

Open-source firmware for the Life Board, a rectangular touch-screen life
counter for card games (1 to 4 players, battery powered). It is the sibling of
[OpenPuck](https://github.com/wavemoran/openpuck), which does the same for a
round 1 to 2 player device.

**Status: early development, hardware bring-up in progress.** There is no
installable firmware yet. What exists today is `components/slate_core`, the
hardware-independent game logic, with host unit tests.

## What it will do

- Life, poison and commander damage for 1 to 4 players, with each player's
  numbers rotated to face their seat.
- Tap (±1) and hold (±5, once) counting, in up/down or left/right mode.
- Per-player name, icon and color, with separate defaults for each player count.
- History of changes, game timer and battery display.

## Run the tests

The logic lives in `components/slate_core` (plain C99, no ESP-IDF) and is
tested on your computer:

```sh
pip install gcovr     # once
tools/test.sh         # build, run tests with sanitizers, print coverage
```

You need cmake and a C compiler. The run fails if line coverage of
`slate_core` drops below 95%. See [docs/architecture.md](docs/architecture.md)
for the modules and [CONTRIBUTING.md](CONTRIBUTING.md) to help.

## Trademarks

OpenSlate is an independent fan project. It is in no way affiliated with or
endorsed by MetalFab Tokens; "Life Board" and "Life Puck" are used only to
describe compatible hardware. OpenSlate is in no way affiliated with Disney
or Fantasy Flight Games. Star Wars characters, cards, logos, and art are
property of Disney and/or Fantasy Flight Games. The aspect icons in
assets/icons/aspects/ are not covered by the Apache-2.0 license of this
project.

## License

Apache License 2.0 (see [LICENSE](LICENSE)), except the aspect icons noted
above. Third-party notices are in [NOTICE](NOTICE).
