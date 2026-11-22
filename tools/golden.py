#!/usr/bin/env python3
"""Compare the host-rendered screens with the design screenshots.

    python tools/golden.py [--max PERCENT] [--out DIR] [scene ...]

For each PNG in build-screenshots/out/ (or just the named scenes), compares it
with docs/design/screens/<name>.png and prints the share of pixels whose largest
channel difference is above 24 (the design is true color; the device is RGB565
and LVGL's text and edges are not the browser's, so a small share is normal).
Writes a diff image to build-screenshots/diff/<name>.png (changed pixels in
red over a dimmed copy of the design). Exits nonzero if any scene is over
--max percent, or its size differs from the design.
Needs Pillow.
"""
import argparse
import os
import sys

from PIL import Image, ImageChops

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
THRESHOLD = 24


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
        if not os.path.exists(design) or not os.path.exists(rendered):
            print("%-24s missing %s" % (name, "design" if not os.path.exists(design) else "render"))
            failed = True
            continue
        pct, size_a, size_b, img = compare(rendered, design)
        if pct is None:
            print("%-24s size %s, design is %s" % (name, size_a, size_b))
            failed = True
            continue
        img.save(os.path.join(diff_dir, name + ".png"))
        over = pct > args.max
        failed |= over
        print("%-24s %6.2f %% differ%s" % (name, pct, "  OVER %.2f" % args.max if over else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
