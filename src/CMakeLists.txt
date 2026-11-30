cmake_minimum_required(VERSION 3.10)
project(xgp-v3-screen)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)

set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "")
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "")
add_subdirectory(lvgl)
target_include_directories(lvgl PUBLIC ${PROJECT_SOURCE_DIR} ui)

find_path(UCI_INCLUDE_DIR uci.h)
find_library(UCI_LIBRARY uci)
file(GLOB UI_SOURCES ui/*.c ui/components/*.c ui/images/*.c ui/screens/*.c)
add_executable(zz_xgp_screen
    main.c
    gc9307_spi.c
    modem.c
    screen_config.c
    screen_manager.c
    screen_schedule.c
    system_metrics.c
    temperature_page.c
    traffic_stats.c
    ui/fonts/ui_font_MiSans16.c
    ui/fonts/ui_font_MiSans24.c
    ${UI_SOURCES}
)
target_include_directories(zz_xgp_screen PRIVATE "${UCI_INCLUDE_DIR}")
target_link_libraries(zz_xgp_screen PRIVATE lvgl "${UCI_LIBRARY}" m)

install(TARGETS zz_xgp_screen DESTINATION bin)
