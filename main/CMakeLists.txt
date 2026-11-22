idf_component_register(SRCS "main.c" "display.c" "frame_pack.c" "logo.c" "ui_boot.c"
                            "battery.c" "counter.c" "ui.c" "ui_counter.c" "ui_hub.c" "ui_ring.c" "power.c"
                            "images/aspect_icons.c"
                            "fonts/slate_font_128.c" "fonts/slate_font_88.c" "fonts/slate_font_64.c"
                            "fonts/slate_font_28.c" "fonts/slate_font_17.c" "fonts/slate_font_13.c"
                       INCLUDE_DIRS "."
                       REQUIRES slate_core esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_ledc
                                esp_lcd esp_timer esp_psram
                       PRIV_REQUIRES esp_app_format)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
