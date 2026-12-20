# Website and browser installer

`site/` is the project's website: plain HTML and CSS with no build step, no
tracking and no requests to other sites. Only the install page runs scripts.

| Files | What they are |
| --- | --- |
| `index.html`, `build.html`, `guide.html` | What OpenSlate is, parts and assembly, how to play |
| `install.html` | The installer. `js/app.js` wires the page and `js/ui.js` draws the steps |
| `js/flow.js` | The install, step by step. All I/O is injected, so tests can fake it |
| `js/device.js`, `js/transport.js`, `js/flashio.js` | Connecting, USB serial, writing and checking |
| `js/images.js` | Firmware files, partition table and what to write |
| `vendor/esptool-js/` | Espressif's flasher, unmodified (see its README) |
| `img/screens/` | From `tools/screenshots.sh` |
| `img/openslate-render.webp` | From `tools/render/render.py`, with `img/screens/counter-4p.png` on the screen |
| `img/assembly/` | Copies of the PNGs in `docs/images/assembly/`; update both together |
| `test/` | Tests; not published |

## What an install does

1. Downloads the firmware from the same site and checks size and SHA-256.
2. Connects and refuses anything that isn't an ESP32-S3 with 16 MB of flash.
3. Compares the partition table on the board with the new one.
   - **Same:** an update. Only the bootloader, table and app are written, so the
     saved game and settings (`storage`) stay.
   - **Different:** a new board or other software. The page asks first, then
     clears every data partition before it writes the new table.
4. Checks every write against the board's own MD5 and restarts it.

An install that stops partway can always be run again from the start. Don't
write the merged release image over a board you want to update: it would erase
the saves.

**Changing `partitions.csv` makes every update a fresh install** and erases
saved games and settings.

## Browsers

It needs Web Serial: Chrome or Edge, or Firefox 159 or newer, on a computer.

Chrome and other Chromium browsers on macOS damage bytes of value `0xFF` that
come from the board. The installer never reads flash contents, only short
answers, but an MD5 can contain `0xFF` too. `compareRegion` then splits the
region and compares the halves, whose MD5s are different. If no answer is
readable it stops instead of guessing.

| Browser | Tested on a board |
| --- | --- |
| Chrome on macOS | Yes (Chrome 159, 2026-12-19): first install over a different partition table, and updates that kept the saves. Also with a test build whose MD5s all contain `0xFF`; its log was not kept, so whether the split ran is not known |
| Chrome, Edge on Windows and Linux | Not yet |
| Firefox on macOS | Update: yes (Firefox 162, 2026-12-19, about 8 s, saves kept). First install: not yet |
| Firefox on Windows and Linux | Not yet |

Not tested: a board that still has its factory software.

## Try it on your computer

```sh
tools/test-site.sh
idf.py build
python3 tools/site.py --build-dir build --version dev --force
python3 -m http.server -b 127.0.0.1 -d build-site 8000
```

Open <http://localhost:8000/>. The install page really writes to the board.

## Publishing

`release.yml` builds the firmware for each release, signs where it came from and
calls `pages.yml`, which publishes `site/` with that firmware on GitHub Pages. To
publish a website fix between releases, run the Pages workflow by hand.
