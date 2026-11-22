#!/bin/sh
# Render the UI screens on the host (the real UI code with the hardware
# stubbed out) into build-screenshots/out/NAME.png at device pixels. Needs
# cmake and a C compiler; the network is used only to fetch LVGL and the PNG
# writer the first time. Compare with the design using tools/golden.py.
#   tools/screenshots.sh                  all scenes
#   tools/screenshots.sh 01-boot          only these scenes
set -e
cd "$(dirname "$0")/.."
BUILD=build-screenshots

cmake -S tools/screenshots -B "$BUILD" > /dev/null
cmake --build "$BUILD" --parallel > /dev/null
mkdir -p "$BUILD/out"
"$BUILD/screenshots" "$@"
