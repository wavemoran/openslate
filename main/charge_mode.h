// Charging mode (SPEC card 18): USB was plugged into a switched-off board, the
// AXP2101 powered it on, and the app shows the charging screen instead of
// starting the game. The decisions are in slate_charge_mode (slate_core); this
// is the glue to the PMIC, the key, the display and the sleep settings. It
// never saves anything and never resets the chip, so it cannot loop.
#pragma once

#include <stdbool.h>

// Decide at startup. Call after display_init and the landscape rotation, before
// the boot screen is drawn. Returns false (nothing changed on the screen) for a
// normal start: any reset but power-on (flashing resets with another reason),
// or any doubt about the PMIC, the power-on source, VBUS or the battery. On true
// the charging screen is on the panel and the backlight is at 10 %; call
// charge_mode_run next.
bool charge_mode_enter(void);

// Run charging mode: update the screen (percent and charging every 10 s), watch
// VBUS (every 1 s) and the power key (every 20 to 50 ms). Light sleep is on.
// Touch does nothing. Returns when the key is pressed (or VBUS is back after a
// power-off that did not work): the screen is gone and the backlight is off,
// ready for the boot screen. If USB is unplugged it switches the board off and
// does not return; if that does not work it retries every few seconds.
void charge_mode_run(void);
