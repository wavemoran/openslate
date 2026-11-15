# Host-side unit tests for components/slate_core (no ESP-IDF needed).
#   cmake -S test/host -B build-host -DCOVERAGE=ON && cmake --build build-host
#   ctest --test-dir build-host --output-on-failure
# or simply: tools/test.sh
#
# Every test_*.c in this directory becomes a test executable automatically,
# so adding a test for a new module only means adding a file.
cmake_minimum_required(VERSION 3.16)
project(openslate_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(COVERAGE "Instrument slate_core for coverage" OFF)
option(SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" ON)

include(FetchContent)
FetchContent_Declare(unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(unity)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../components/slate_core slate_core)

set(WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror)
target_compile_options(slate_core PRIVATE ${WARNINGS})
if(COVERAGE)
    target_compile_options(slate_core PRIVATE --coverage -O0 -g)
    target_link_options(slate_core PUBLIC --coverage)
endif()
if(SANITIZE)
    set(SAN -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_compile_options(slate_core PRIVATE ${SAN})
    target_link_options(slate_core PUBLIC ${SAN})
endif()

enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.c)
foreach(src ${TEST_SOURCES})
    get_filename_component(file ${src} NAME_WE)
    string(REGEX REPLACE "^test_" "" name ${file})
    add_executable(${file} ${src})
    target_link_libraries(${file} PRIVATE slate_core unity)
    target_compile_options(${file} PRIVATE -Wall -Wextra -Werror)
    if(SANITIZE)
        target_compile_options(${file} PRIVATE ${SAN})
    endif()
    add_test(NAME ${name} COMMAND ${file})
endforeach()
