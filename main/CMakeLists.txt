idf_component_register(SRCS "main.c" "charge_mode.c" "display.c" "frame_pack.c" "logo.c" "ui_boot.c"
                            "battery.c" "storage.c" "counter.c" "ui.c" "ui_counter.c" "ui_hub.c" "ui_ring.c" "ui_text.c" "ui_card.c" "ui_card_reset.c" "ui_card_setup.c"
                            "ui_card_timer.c" "ui_card_settings.c" "ui_card_history.c" "ui_card_player.c" "ui_card_keyboard.c" "ui_card_color.c" "ui_power_screens.c" "power.c" "power_stats.c" "pmic.c"
                            "images/aspect_icons.c"
                            "fonts/slate_font_236.c" "fonts/slate_font_200.c" "fonts/slate_font_88.c" "fonts/slate_font_64.c"
                            "fonts/slate_font_28.c" "fonts/slate_font_22.c" "fonts/slate_font_17.c" "fonts/slate_font_13.c"
                       INCLUDE_DIRS "."
                       REQUIRES slate_core freertos esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_ledc
                                esp_lcd esp_timer esp_psram nvs_flash esp_pm
                       PRIV_REQUIRES esp_app_format)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
