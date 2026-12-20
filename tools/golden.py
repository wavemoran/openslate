#!/usr/bin/env python3
"""Compare the host-rendered screens with the design screenshots.

    python tools/golden.py [--max PERCENT] [--out DIR] [scene ...]

For each PNG in build-screenshots/out/ (or just the named scenes), compares it
with docs/design/screens/<name>.png and prints the share of pixels whose largest
channel difference is above 24 (the design is true color; the device is RGB565
and LVGL's text and edges are not the browser's, so a small share is normal).
Writes a diff image to build-screenshots/diff/<name>.png (changed pixels in
red over a dimmed copy of the design). Scenes with no reference PNG are skipped (reported as "no reference").
Exits nonzero if any scene is over
--max percent, or its size differs from the design.
Needs Pillow.
"""
import argparse
import os
import sys

from PIL import Image, ImageChops

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
THRESHOLD = 24


# The design PNGs were rendered in a browser that fell back to a system font
# instead of Atkinson Hyperlegible Next (their "1" has a foot and their "0" has
# no slash; the real font has the opposite). Scenes with large digits therefore
# differ in glyph shape even when every element is placed exactly. These limits
# replace --max for those scenes; tighten them if the references are re-rendered
# with fonts/AtkinsonHyperlegibleNext-Bold.ttf.
SCENE_MAX = {
    # 02 and 03: bigger numbers (owner decisions 2026-12-19: 236 px in 1P, 188 px
    # in 2P, the references still draw 128 px; the 1P name is 28 px and the icons
    # 40 x 45, the 2P name 22 px, the references 17 px, 22 x 24 and 20 x 22; 2P icons now 28 x 32 and the number 200 px).
    # Measured 02 14.06 (icons 40 x 45), 03 15.93; 03 shows a 9, now with the line under it (decision 2026-12-19): 16.24.
    "02-counter-1p": 14.2,
    "03-counter-2p": 16.3,
    "05-counter-4p": 5.5,
    # Measured 7.01: about half is the dimmed damage numbers behind the ring (the
    # same fallback-font glyph shapes), the rest the ring's 17 and 13 px text.
    "06-ring-menu": 7.5,
    # The cards are mostly text, and the design PNGs' fallback font differs from
    # Atkinson in every glyph (widths too), so text-heavy cards stay well above
    # 2 % although every box, button and baseline is placed to the pixel (the
    # buttons and tiles match the PNGs exactly). Measured: 08 6.93, 09 4.95,
    # 10 2.86, 12 6.32. 14 is in DEVIATES_DEFAULTS: the design PNG still shows
    # the dropped "3P end seat" and "Hold step" cells (15.13 now). 17 (2.44) and 18 (3.87)
    # contain the annotation text the firmware does not draw (and the 62 %).
    # 11 (3.06), 13 (4.04) and 15 (2.09) are the same story: every label, name
    # and number is in the fallback font (13 also draws its arrows with a line, the
    # design with a glyph); the boxes, icons, keys and circles are placed to the pixel.
    "11-player-card": 3.6,
    "13-history-card": 4.6,
    "15-keyboard": 2.6,
    "08-reset-card": 7.7,
    "09-game-setup": 5.5,
    # 10 selects 2 players, so the 2P facing row (owner decision 2026-12-19; not in the reference
    # PNG) shows: 15.87 measured, 2.86 without it.
    "10-game-setup-portrait": 16.0,
    # 12: the 55 / 75 quick buttons under the stepper (owner decision 2026-12-19)
    # are not in the reference PNG and move the stepper up; measured 14.58.
    "12-timer-card": 14.7,
    "14-settings-card": 10.0,
    # 17: the firmware no longer draws the dim seams the reference PNG still shows
    # (owner decision 2026-12-19, 560 px); measured 2.81, limit unchanged.
    "17-power-off": 2.9,
    "18-charging": 4.4,
}


# Scenes that deviate from their reference PNG on purpose. The references
# (docs/design/screens) predate the owner's decisions of 2026-11-30:
#  - the seat order (SPEC section 3) and the default players: seats now run P1
#    near-left, P2 near-right, P3 far-left, P4 far-right (2P: P1 bottom, P2 top)
#    with the default names and colors Rey (blue), Kylo Ren (green text), Osha
#    (yellow text), Darth Sidious (red);
#  - counting: a hold is a single +/-5, so the Settings card no longer has the
#    "Hold step" cell the 14 reference still draws.
# A scene is listed only if it shows one of these and cannot be scripted to match
# the reference. They are reported as "deviates (owner decision)", never fail,
# and keep their limit only for information. Scenes whose reference can still be
# met (the 1P and 2P counters are scripted with the design's names and colors;
# the ring's board is dimmed and passes) are not here.
# Remove an entry when its reference PNG is re-rendered.
DEVIATES_DEFAULTS = {
    "05-counter-4p",
    "13-history-card",
    "14-settings-card",
}


def compare(rendered, design):
    a = Image.open(rendered).convert("RGB")
    b = Image.open(design).convert("RGB")
    if a.size != b.size:
        return None, a.size, b.size, None
    diff = ImageChops.difference(a, b)
    mask = Image.new("L", a.size, 0)
    dpx, mpx = diff.load(), mask.load()
    bad = 0
    for y in range(a.size[1]):
        for x in range(a.size[0]):
            if max(dpx[x, y]) > THRESHOLD:
                mpx[x, y] = 255
                bad += 1
    out = Image.eval(b, lambda v: v // 4)
    out.paste(Image.new("RGB", a.size, (255, 0, 0)), mask=mask)
    return 100.0 * bad / (a.size[0] * a.size[1]), a.size, b.size, out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("scenes", nargs="*")
    ap.add_argument("--max", type=float, default=2.0, help="largest allowed mismatch in percent")
    ap.add_argument("--out", default=os.path.join(ROOT, "build-screenshots", "out"))
    args = ap.parse_args()

    names = args.scenes or sorted(f[:-4] for f in os.listdir(args.out) if f.endswith(".png"))
    diff_dir = os.path.join(ROOT, "build-screenshots", "diff")
    os.makedirs(diff_dir, exist_ok=True)
    failed = False
    for name in names:
        design = os.path.join(ROOT, "docs", "design", "screens", name + ".png")
        rendered = os.path.join(args.out, name + ".png")
        if not os.path.exists(rendered):
            print("%-24s missing render" % name)
            failed = True
            continue
        if not os.path.exists(design):
            print("%-24s no reference" % name)
            continue
        pct, size_a, size_b, img = compare(rendered, design)
        if pct is None:
            print("%-24s size %s, design is %s" % (name, size_a, size_b))
            failed = True
            continue
        img.save(os.path.join(diff_dir, name + ".png"))
        limit = SCENE_MAX.get(name, args.max)
        if name in DEVIATES_DEFAULTS:
            print("%-24s %6.2f %% differ  deviates (owner decision)" % (name, pct))
            continue
        over = pct > limit
        failed |= over
        print("%-24s %6.2f %% differ%s" % (name, pct, "  OVER %.2f" % limit if over else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
