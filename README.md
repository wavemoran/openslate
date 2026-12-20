<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/openslate-lockup.svg">
    <img src="docs/brand/openslate-lockup-light.svg" alt="OpenSlate" width="360">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/wavemoran/openslate/actions/workflows/ci.yml"><img src="https://github.com/wavemoran/openslate/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
</p>

# OpenSlate

OpenSlate is free, open-source firmware for a touch-screen damage counter for
Star Wars: Unlimited. It lies flat on the table between 1 to 4 players and runs
on a small battery-powered board you can buy off the shelf. In its case it is
about the size of a deck of cards. It is the rectangular sibling of
[OpenPuck](https://github.com/wavemoran/openpuck), a round counter for 1 or 2
players.

| Four players | One player | Menu |
|:---:|:---:|:---:|
| <img src="docs/images/counter-4p.png" width="260" alt="Four player counter, each quarter facing its player, with the timer and battery in the center"> | <img src="docs/images/counter-1p.png" width="260" alt="One player counter with the name, aspect icons, damage and timer"> | <img src="docs/images/menu.png" width="260" alt="Ring menu with History, Timer, Game setup, Settings, Players and Reset"> |

**[Install it from your browser](https://wavemoran.github.io/openslate/install.html)** ·
[Build one](https://wavemoran.github.io/openslate/build.html) ·
[How to use it](https://wavemoran.github.io/openslate/guide.html)

**Status: early development.** The first version is out and is being tested in
play. See the [release notes](https://github.com/wavemoran/openslate/releases)
for what is new and what is still untested.

## What it does

- **Count damage** for 1 to 4 players, from 0 to 99. Tap to add or subtract 1,
  hold to change by 5. Two players can tap at the same moment.
- **Faces each player.** With two players, both sides can also face the same way.
- **Underlined 6 and 9**, so nobody mixes them up from across the table.
- **Running change** shows how much a burst of taps added up to.
- **Round timer** from 5 to 90 minutes, then overtime. It keeps going when you
  reset the game, for best-of-three rounds.
- **History** of the last 200 changes in the game.
- **Players:** a name, up to three aspect icons and colors for each, remembered
  separately for each number of players.
- **Battery** display, adjustable brightness and auto-off.
- **Remembers** your game and settings when it is switched off.

## Hardware

OpenSlate runs on the **Waveshare ESP32-S3-Touch-LCD-3.5B** with a 3.7 V LiPo
battery. Other boards are not supported. [case/](case/README.md) has a
3D-printable case in two button styles, the parts list and assembly steps with
pictures.
**Check the battery's polarity before you plug it in.** The technical details are
in [docs/hardware.md](docs/hardware.md).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/assembly/dark/D-finished-dark.png">
  <img src="docs/images/assembly/light/D-finished-light.png" width="480" height="360" alt="Finished OpenSlate with the four-player counter on its screen, the USB-C opening on a short end and the power button, which is also the back button, on a long side">
</picture>

## Build and flash

You need [ESP-IDF 6.1](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/get-started/index.html).
With its environment active and the board connected over USB:

```sh
idf.py build flash
```

This replaces the software that came with the board. To be able to go back, save
a copy of it first:

```sh
esptool --chip esp32s3 read-flash 0 0x1000000 stock-backup.bin
```

## Run the tests

The game logic lives in `components/slate_core` (plain C99, no ESP-IDF) and is
tested on your computer. You need cmake and a C compiler:

```sh
pip install gcovr       # once
tools/test.sh           # unit tests with sanitizers and coverage
tools/screenshots.sh    # render the real screens to PNG files
```

See [docs/architecture.md](docs/architecture.md) for how it fits together and
[CONTRIBUTING.md](CONTRIBUTING.md) to help. Questions and problems:
[SUPPORT.md](SUPPORT.md).

## Trademarks

OpenSlate is an independent fan project. It is not affiliated with or endorsed
by Disney, Lucasfilm, Fantasy Flight Games or Waveshare. Star Wars characters,
cards, logos and art are property of Disney and/or Fantasy Flight Games. The
aspect icons are not covered by this project's license; [NOTICE](NOTICE) lists
where they are used.

## License

Apache License 2.0 (see [LICENSE](LICENSE)), except the aspect icons noted
above. Third-party notices are in [NOTICE](NOTICE).
