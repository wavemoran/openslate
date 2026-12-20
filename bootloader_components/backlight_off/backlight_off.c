// Drive the backlight pin (GPIO6, active high) low as early as the second
// stage bootloader allows. After a power-on or reset the pin is a floating
// input, and on this board that lights the backlight at full brightness until
// the app configures the PWM: a bright flash before the boot logo (seen
// 2026-12-19). The ROM's own start (tens of ms) is before this and cannot be
// covered from software.
//
// Called by the bootloader before anything is initialized: no BSS, no logging,
// no flash access, only direct register writes.
//
// GPIO6 is hard-coded: it is BOARD_PIN_BACKLIGHT in main/board.h, and
// main/display.c has a static check that the two agree.
#include "soc/gpio_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/io_mux_reg.h"

#define BACKLIGHT_PIN 6

// Keeps this file in the link (the hooks are weak symbols, see CMakeLists.txt).
void bootloader_hooks_include(void)
{
}

void bootloader_before_init(void)
{
    // 1. The output latch low, so the pad is low the moment it drives.
    REG_WRITE(GPIO_OUT_W1TC_REG, 1u << BACKLIGHT_PIN);
    // 2. The pad is a plain GPIO (function 1), with no pull-up or pull-down.
    REG_SET_FIELD(IO_MUX_GPIO6_REG, MCU_SEL, PIN_FUNC_GPIO);
    REG_CLR_BIT(IO_MUX_GPIO6_REG, FUN_PU | FUN_PD);
    // 3. The pad's output comes from the GPIO latch (not a peripheral signal),
    //    and its output enable from the GPIO enable register.
    REG_WRITE(GPIO_FUNC6_OUT_SEL_CFG_REG, SIG_GPIO_OUT_IDX);
    // 4. Last: drive it.
    REG_WRITE(GPIO_ENABLE_W1TS_REG, 1u << BACKLIGHT_PIN);
}
