// Charging mode (SPEC card 18): USB was plugged into a switched-off board, the
// AXP2101 powered it on, and the app shows the charging screen instead of
// starting the game. The decisions are in slate_charge_mode (slate_core); this
// is the glue to the PMIC, the key, the display and the sleep settings. It
// never saves anything and never resets the chip, so it cannot loop.
#pragma once

#include <stdbool.h>

// The very first thing in app_main, before anything that can fail: reads and
// clears the one-shot request left by charge_mode_off_restart. A request counts
// only if the reset reason is a software restart; it is cleared at every start,
// so a crash or reset loop can never repeat it.
void charge_mode_take_request(void);

// The board is switching off (hold or auto-off, after the save, the dark screen
// and the key release). If USB is plugged in and the battery state is good:
// leave the one-shot request and restart into charging mode, and do not return.
// Returns false (nothing done) on battery or in any doubt: the caller powers off
// for real.
bool charge_mode_off_restart(void);

// Decide at startup. Call after display_init and the landscape rotation, before
// the boot screen is drawn. Returns false (nothing changed on the screen) for a
// normal start: any reset but power-on (flashing resets with another reason),
// or any doubt about the PMIC, the power-on source, VBUS or the battery. Also
// charging mode after a software restart requested by charge_mode_off_restart
// (the power-on source is not needed then). If that restart finds USB gone, it
// switches the board off here (it returns only if that does not work). On true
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
