#!/bin/sh
# Regenerate the LVGL bitmap fonts in main/fonts/ from fonts/*.ttf.
# Only needed when changing fonts; the generated C files are committed, so
# normal builds don't need this.
# Requires Node.js; uses lv_font_conv 1.5.3 via npx.
#   tools/gen_fonts.sh
set -e
cd "$(dirname "$0")/.."
# Atkinson Hyperlegible Next Bold, from
# github.com/googlefonts/atkinson-hyperlegible-next (fonts/ttf/) at commit
# 7925f50f649b3813257faf2f4c0b381011f434f1. SIL Open Font License 1.1
# (fonts/OFL.txt, NOTICE).
TTF=fonts/AtkinsonHyperlegibleNext-Bold.ttf
OUT=main/fonts
CONV="npx --yes lv_font_conv@1.5.3"
mkdir -p "$OUT"

gen() {  # name size range
    $CONV --font "$TTF" --size "$2" --bpp 4 --format lvgl --no-compress \
        --range "$3" --lv-include lvgl.h --lv-font-name "$1" -o "$OUT/$1.c"
}

DIGITS=0x30-0x39
MINUS=0x2212   # U+2212 MINUS SIGN, used for the real minus in "−3"
# Text sizes: printable ASCII plus U+2212, U+00B7 and U+2026.
# The font has no arrow (U+2192), so the history "→ 7" needs a drawn arrow or
# a fallback font.
TEXT="0x20-0x7E,0x2212,0xB7,0x2026,0xB1,0x2013"

gen slate_font_236 236 "$DIGITS,0x2B,$MINUS"          # damage, 1P (digits + -)
gen slate_font_200 200 "$DIGITS,0x2B,$MINUS"          # damage, 2P
gen slate_font_88  88  "$DIGITS,0x2B,$MINUS"          # damage, small frames
gen slate_font_64  64  "$DIGITS,0x3A,0x2B,$MINUS,0x25" # timer, charging: 41:08, +03:12, 62%
gen slate_font_28  28  "$TEXT"                        # running change, hints, card headings, the 1P name
gen slate_font_22  22  "$TEXT"                        # the 2P name, the second 1P name size
gen slate_font_17  17  "$TEXT"                        # names, labels, buttons
gen slate_font_13  13  "$TEXT"                        # secondary text
echo "Generated fonts in $OUT/"
