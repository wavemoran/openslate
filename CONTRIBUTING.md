# Contributing to OpenSlate

Thanks for helping. Bug reports, ideas, docs fixes and code are all welcome.
Please read the [Code of Conduct](CODE_OF_CONDUCT.md) first.

OpenSlate is in early development. The firmware runs on the board; see the
[README](README.md) for how to build it.

## Ground rule

Contributions must be your own work. **Do not include code, binaries, images
or other assets that you do not have the right to share**, including anything
copied from another product's firmware or from game publishers. OpenSlate is
written from scratch and has to stay that way.

## Tests

Game logic lives in `components/slate_core`, which has no hardware dependencies
and is tested on your computer:

```sh
pip install gcovr     # once
tools/test.sh         # build, run tests (with sanitizers), coverage report
```

You need cmake and a C compiler. The run fails if line coverage of
`slate_core` drops below 95%. GitHub Actions runs the tests on every push.
Add or update tests in `test/host/` with your change; every `test_*.c` file
there is built and run automatically.

## Code layout

```
components/slate_core/  device-independent game logic (no ESP-IDF), unit-tested
main/                   the app: screens (LVGL), display, touch, power, storage
test/host/              Unity unit tests for slate_core
tools/test.sh           run unit tests with a coverage report
tools/screenshots.sh    render the real screens on your computer
tools/golden.py         compare those screens with the design
site/                   the website and browser installer (docs/website.md)
tools/test-site.sh      test the website (Node 22+, Python 3)
docs/architecture.md    the modules and how they fit together
docs/design/SPEC.md     how every screen looks and behaves
docs/hardware.md        the board, its pins and what we measured
```

The rule of thumb: **`slate_core` holds the logic and is tested; anything that
talks to hardware stays thin glue.** If you can put a decision in `slate_core`,
do. `slate_core` is plain C99 with no ESP-IDF includes, and every public symbol
starts with `slate_`.

## Style

- Match the surrounding code: naming, comment style, formatting.
- Use US English in code, comments and docs.
- Keep comments to the "why". Keep user-facing docs in plain words.
- Code must build with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror`.

## Pull requests

1. Branch from `main`.
2. Make your change, with tests and updated docs.
3. Open a pull request. **The title must be a
   [Conventional Commit](https://www.conventionalcommits.org/)**, such as
   `feat: add a low battery warning` or `fix: keep the timer paused after boot`.
   Pull requests are squash-merged, so the title becomes the commit message.
4. CI must pass.
5. A maintainer reviews and merges.

Releases are made automatically from those commit messages with
release-please.
