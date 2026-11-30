cmake_minimum_required(VERSION 3.10)
project(xgp-v3-screen)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(EXECUTABLE_OUTPUT_PATH "${PROJECT_SOURCE_DIR}/bin" CACHE PATH "Screen executable output directory")
set(XGP_LVGL_DIR "${PROJECT_SOURCE_DIR}/lvgl" CACHE PATH "Directory containing the pinned LVGL sources")
option(XGP_BUILD_TESTS "Build native regression tests" OFF)

set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
add_subdirectory("${XGP_LVGL_DIR}" lvgl-build)
target_include_directories(lvgl PUBLIC ${PROJECT_SOURCE_DIR} ui)

find_path(UCI_INCLUDE_DIR uci.h)
find_library(UCI_LIBRARY uci)
get_filename_component(LVGL_PARENT_DIR "${XGP_LVGL_DIR}" DIRECTORY)
file(GLOB UI_SOURCES ui/*.c ui/components/*.c ui/images/*.c ui/screens/*.c)
add_library(screen_core STATIC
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
target_include_directories(screen_core PUBLIC ${PROJECT_SOURCE_DIR} "${LVGL_PARENT_DIR}" PRIVATE "${UCI_INCLUDE_DIR}")
target_link_libraries(screen_core PUBLIC lvgl "${UCI_LIBRARY}" m)

add_executable(zz_xgp_screen main.c gc9307_spi.c)
target_link_libraries(zz_xgp_screen PRIVATE screen_core)
install(TARGETS zz_xgp_screen DESTINATION bin)

if(XGP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(../tests tests)
endif()
