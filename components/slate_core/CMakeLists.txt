# slate_core: device-independent game logic. No ESP-IDF dependencies, so it
# builds both as an ESP-IDF component and as a plain library for host tests.
set(SLATE_CORE_SRCS
    src/game.c
    src/player.c
    src/layout.c
    src/gesture.c
    src/power_key.c
    src/auto_off.c
    src/charge_mode.c
    src/touch.c
    src/counting.c
    src/save_policy.c
    src/state_codec.c
    src/timer.c
    src/history.c
    src/settings.c
    src/battery.c
    src/color.c
    src/number.c)

if(ESP_PLATFORM)
    idf_component_register(SRCS ${SLATE_CORE_SRCS} INCLUDE_DIRS "include")
else()
    add_library(slate_core STATIC ${SLATE_CORE_SRCS})
    target_include_directories(slate_core PUBLIC include)
    target_link_libraries(slate_core PUBLIC m)
endif()
