#pragma once

#include "lvgl.h"

// The boot splash (docs/design/screens/01-boot.png): a black 480x320 landscape
// screen with the mark centered and "OPENSLATE · v0.1" at the bottom. Builds
// it on the active screen of the default display, which must already be in
// landscape (display_set_rotation(true)).
void ui_boot_show(void);
