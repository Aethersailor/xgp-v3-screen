// SPDX-License-Identifier: GPL-3.0-or-later
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "screen_config.h"
#include "screen_manager.h"

static void write_config(const char *path, const char *data)
{
    FILE *file = fopen(path, "w");
    assert(file);
    assert(fputs(data, file) >= 0);
    assert(fclose(file) == 0);
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

int main(void)
{
    char directory[] = "/tmp/xgp-config-test-XXXXXX";
    assert(mkdtemp(directory));
    char path[sizeof(directory) + sizeof("/xgp_screen")];
    snprintf(path, sizeof(path), "%s/xgp_screen", directory);

    write_config(path,
        "config\tscreen \"main\"\n"
        "\toption\tenabled \"1\"\n"
        " option backlight_percent '30'\n"
        " option default_delay '2500'\n"
        " option schedule_mode fixed\n"
        " option schedule_on '22:00'\n"
        " option schedule_off '07:00'\n"
        "config traffic settings\n"
        " list interfaces \"wwan\"\n"
        " list\tinterfaces eth0\n"
        "config page system_info\n"
        " option enabled 0\n"
        "config page network_info\n"
        " option order '1'\n"
        " option delay 0\n");
    assert(load_screen_config(path) == 0);
    assert(g_screen_config.enabled && g_screen_config.backlight_percent == 30);
    assert(g_screen_config.default_delay == 2500);
    assert(g_screen_config.schedule.mode == SCREEN_SCHEDULE_FIXED);
    assert(g_screen_config.schedule.on_minute == 22 * 60 && g_screen_config.schedule.off_minute == 7 * 60);
    assert(g_screen_config.traffic.interface_count == 2);
    assert(!strcmp(g_screen_config.traffic.interfaces[0], "wwan"));
    assert(!strcmp(g_screen_config.traffic.interfaces[1], "eth0"));
    assert(!g_screen_config.pages[PAGE_SYSTEM_INFO].enabled);
    assert(!g_screen_config.pages[PAGE_TEMPERATURE].enabled);
    assert(g_screen_config.page_order[0] == PAGE_NETWORK_INFO);
    assert(g_screen_config.pages[PAGE_NETWORK_INFO].delay == 0);

    write_config(path,
        "config screen main\n option enabled 1\n option default_delay 0\n option scroll_type none\n"
        "config page system_info\n option delay 0\n"
        "config page system_status\n option enabled 0\n"
        "config page network_info\n option enabled 0\n"
        "config page modem_info\n option enabled 0\n"
        "config page modem_signal\n option enabled 0\n"
        "config page traffic\n option enabled 0\n");
    assert(load_screen_config(path) == 0);
    assert(g_screen_config.enabled_page_count == 1 && g_screen_config.traffic.interface_count == 4);
    assert(g_screen_config.default_delay == 5000 && g_screen_config.pages[PAGE_SYSTEM_INFO].delay == 0);
    assert(unlink(path) == 0 && rmdir(directory) == 0);

    lv_init();
    lv_display_t *display = lv_display_create(320, 240);
    assert(display);
    static uint32_t buffer[320 * 24 * sizeof(uint16_t) / sizeof(uint32_t)];
    lv_display_set_buffers(display, buffer, NULL, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    ui_init_screens_only();
    screen_manager_init();
    screen_manager_start();
    alarm(5);
    lv_tick_inc(1);
    lv_timer_handler();
    alarm(0);
    assert(screen_manager_current() == PAGE_SYSTEM_INFO);
    assert(!strcmp(lv_label_get_text(ui_txtSystemInfo1), "(1/1)"));
    screen_manager_stop();
    lv_display_delete(display);
    lv_deinit();
    return 0;
}
