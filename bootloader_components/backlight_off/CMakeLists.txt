idf_component_register(SRCS "backlight_off.c" PRIV_REQUIRES soc)

# The hooks are weak symbols, so the linker would drop this component. See the
# bootloader_hooks_include() function in backlight_off.c and the same trick in
# the ESP-IDF example custom_bootloader/bootloader_hooks.
