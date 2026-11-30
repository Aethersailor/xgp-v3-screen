// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 zzzz0317

#include "screen_config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <uci.h>

// 全局配置实例
screen_config_t g_screen_config;

// 初始化默认配置
void init_default_config(void)
{
    g_screen_config.enabled = false;  // 默认禁用，需要用户明确启用
    g_screen_config.backlight_percent = DEFAULT_BACKLIGHT_PERCENT;
    g_screen_config.schedule = (screen_schedule_t){
        .mode = SCREEN_SCHEDULE_ALWAYS,
        .on_minute = -1,
        .off_minute = -1,
        .latitude = NAN,
        .longitude = NAN
    };
    g_screen_config.max_fps = DEFAULT_MAX_FPS;
    g_screen_config.scroll_type = SCROLL_TYPE_SLIDE_UP;
    g_screen_config.default_delay = DEFAULT_PAGE_DELAY;
    g_screen_config.skip_boot = false;
    g_screen_config.skip_splash = false;

    // 配置中缺少温度页时，沿用已有轮播。
    for (int i = 0; i < PAGE_COUNT; i++) {
        g_screen_config.pages[i].type = (page_type_t)i;
        g_screen_config.pages[i].enabled = i != PAGE_TEMPERATURE;
        g_screen_config.pages[i].delay = DEFAULT_PAGE_DELAY;
        g_screen_config.pages[i].order = i + 1;
        g_screen_config.page_order[i] = (page_type_t)i;
    }
    g_screen_config.enabled_page_count = PAGE_COUNT - 1;
    
    // 初始化流量监控默认配置
    g_screen_config.traffic.interface_count = 0;
    g_screen_config.traffic.reset_flag = false;
}

// 页面类型转换函数
const char* page_type_to_name(page_type_t type)
{
    switch (type) {
        case PAGE_SYSTEM_INFO: return "system_info";
        case PAGE_SYSTEM_STATUS: return "system_status";
        case PAGE_NETWORK_INFO: return "network_info";
        case PAGE_MODEM_INFO: return "modem_info";
        case PAGE_MODEM_SIGNAL: return "modem_signal";
        case PAGE_TRAFFIC: return "traffic";
        case PAGE_TEMPERATURE: return "temperature";
        default: return "unknown";
    }
}

page_type_t page_name_to_type(const char* name)
{
    if (strcmp(name, "system_info") == 0) return PAGE_SYSTEM_INFO;
    if (strcmp(name, "system_status") == 0) return PAGE_SYSTEM_STATUS;
    if (strcmp(name, "network_info") == 0) return PAGE_NETWORK_INFO;
    if (strcmp(name, "modem_info") == 0) return PAGE_MODEM_INFO;
    if (strcmp(name, "modem_signal") == 0) return PAGE_MODEM_SIGNAL;
    if (strcmp(name, "traffic") == 0) return PAGE_TRAFFIC;
    if (strcmp(name, "temperature") == 0) return PAGE_TEMPERATURE;
    return PAGE_COUNT; // 无效
}

scroll_type_t scroll_name_to_type(const char* name)
{
    if (strcmp(name, "none") == 0) return SCROLL_TYPE_NONE;
    if (strcmp(name, "fade") == 0) return SCROLL_TYPE_FADE;
    if (strcmp(name, "slide_up") == 0 || strcmp(name, "slide") == 0) return SCROLL_TYPE_SLIDE_UP;
    if (strcmp(name, "slide_down") == 0) return SCROLL_TYPE_SLIDE_DOWN;
    if (strcmp(name, "slide_left") == 0) return SCROLL_TYPE_SLIDE_LEFT;
    if (strcmp(name, "slide_right") == 0) return SCROLL_TYPE_SLIDE_RIGHT;
    if (strcmp(name, "over_up") == 0) return SCROLL_TYPE_OVER_UP;
    if (strcmp(name, "over_down") == 0) return SCROLL_TYPE_OVER_DOWN;
    if (strcmp(name, "over_left") == 0) return SCROLL_TYPE_OVER_LEFT;
    if (strcmp(name, "over_right") == 0) return SCROLL_TYPE_OVER_RIGHT;
    return SCROLL_TYPE_SLIDE_UP; // 默认
}

static int parse_max_fps(const char *value)
{
    if (strcmp(value, "15") == 0) return 15;
    if (strcmp(value, "20") == 0) return 20;
    if (strcmp(value, "25") == 0) return 25;
    return DEFAULT_MAX_FPS;
}

static unsigned int parse_backlight_percent(const char *value)
{
    char *end;
    const long percent = strtol(value, &end, 10);
    if (*end == '\0' && percent >= 10 && percent <= 100 && percent % 10 == 0)
        return (unsigned int)percent;
    return DEFAULT_BACKLIGHT_PERCENT;
}

static screen_schedule_mode_t parse_schedule_mode(const char *value)
{
    if (strcmp(value, "fixed") == 0) return SCREEN_SCHEDULE_FIXED;
    if (strcmp(value, "sun") == 0) return SCREEN_SCHEDULE_SUN;
    return SCREEN_SCHEDULE_ALWAYS;
}

static int parse_clock_time(const char *value)
{
    const char *digits = "0123456789";
    if (strlen(value) != 5 || value[2] != ':' ||
        strspn(value, digits) != 2 || strspn(value + 3, digits) != 2)
        return -1;

    const int hour = (value[0] - '0') * 10 + (value[1] - '0');
    const int minute = (value[3] - '0') * 10 + (value[4] - '0');
    return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

static double parse_coordinate(const char *value, double limit)
{
    while (isspace((unsigned char)*value))
        value++;
    char *end;
    const double degrees = strtod(value, &end);
    if (end == value || end != value + strspn(value, "+-0123456789."))
        return NAN;
    while (isspace((unsigned char)*end))
        end++;
    return *end == '\0' && degrees >= -limit && degrees <= limit ? degrees : NAN;
}

static int parse_integer(const char *value, int minimum, int fallback)
{
    char *end;
    errno = 0;
    const long number = strtol(value, &end, 10);
    if (end == value || *end || errno == ERANGE || number < minimum || number > INT_MAX)
        return fallback;
    return (int)number;
}

// 比较页面order用于排序
static int compare_page_order(const void* a, const void* b)
{
    page_type_t type_a = *(page_type_t*)a;
    page_type_t type_b = *(page_type_t*)b;
    const int order_a = g_screen_config.pages[type_a].order;
    const int order_b = g_screen_config.pages[type_b].order;
    if (order_a != order_b)
        return order_a < order_b ? -1 : 1;
    return (int)type_a - (int)type_b;
}

// 重新计算启用的页面顺序
static void recalculate_page_order(void)
{
    g_screen_config.enabled_page_count = 0;
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (g_screen_config.pages[i].enabled) {
            g_screen_config.page_order[g_screen_config.enabled_page_count++] = (page_type_t)i;
        }
    }
    // 按order排序
    qsort(g_screen_config.page_order, g_screen_config.enabled_page_count, 
          sizeof(page_type_t), compare_page_order);
}

static const char *option_string(struct uci_section *section, const char *name)
{
    const char *value = uci_lookup_option_string(section->package->ctx, section, name);
    return value ? value : "";
}

static void read_screen_section(struct uci_section *section)
{
    g_screen_config.enabled = strcmp(option_string(section, "enabled"), "1") == 0;
    g_screen_config.backlight_percent = parse_backlight_percent(option_string(section, "backlight_percent"));
    g_screen_config.max_fps = parse_max_fps(option_string(section, "max_fps"));
    g_screen_config.scroll_type = scroll_name_to_type(option_string(section, "scroll_type"));
    g_screen_config.default_delay = parse_integer(option_string(section, "default_delay"), 1, DEFAULT_PAGE_DELAY);
    g_screen_config.skip_boot = atoi(option_string(section, "skip_boot")) != 0;
    g_screen_config.skip_splash = atoi(option_string(section, "skip_splash")) != 0;

    screen_schedule_t *schedule = &g_screen_config.schedule;
    schedule->mode = parse_schedule_mode(option_string(section, "schedule_mode"));
    schedule->on_minute = parse_clock_time(option_string(section, "schedule_on"));
    schedule->off_minute = parse_clock_time(option_string(section, "schedule_off"));
    schedule->latitude = parse_coordinate(option_string(section, "latitude"), 90.0);
    schedule->longitude = parse_coordinate(option_string(section, "longitude"), 180.0);
    if ((schedule->mode == SCREEN_SCHEDULE_FIXED &&
         (schedule->on_minute < 0 || schedule->off_minute < 0 || schedule->on_minute == schedule->off_minute)) ||
        (schedule->mode == SCREEN_SCHEDULE_SUN && (isnan(schedule->latitude) || isnan(schedule->longitude))))
        schedule->mode = SCREEN_SCHEDULE_INVALID;
}

static void read_page_section(struct uci_section *section)
{
    page_type_t type = page_name_to_type(section->e.name);
    if (type == PAGE_COUNT)
        return;
    page_config_t *page = &g_screen_config.pages[type];
    page->enabled = parse_integer(option_string(section, "enabled"), 0, page->enabled) != 0;
    page->delay = parse_integer(option_string(section, "delay"), 0, page->delay);
    page->order = parse_integer(option_string(section, "order"), INT_MIN, page->order);
}

static void add_interface(traffic_config_t *traffic, const char *name)
{
    if (*name && strlen(name) < sizeof(traffic->interfaces[0]) &&
        traffic->interface_count < (int)(sizeof(traffic->interfaces) / sizeof(traffic->interfaces[0])))
        strcpy(traffic->interfaces[traffic->interface_count++], name);
}

static void read_traffic_section(struct uci_section *section)
{
    traffic_config_t *traffic = &g_screen_config.traffic;
    traffic->reset_flag = atoi(option_string(section, "reset")) != 0;

    struct uci_option *interfaces = uci_lookup_option(section->package->ctx, section, "interfaces");
    if (!interfaces)
        return;
    if (interfaces->type == UCI_TYPE_LIST) {
        struct uci_element *item;
        uci_foreach_element(&interfaces->v.list, item)
            add_interface(traffic, item->name);
    } else {
        add_interface(traffic, interfaces->v.string);
    }
}

int load_screen_config(const char *path)
{
    init_default_config();
    struct uci_context *ctx = uci_alloc_context();
    if (!ctx)
        return -1;
    struct uci_package *package = NULL;
    /* Loading the absolute file path skips uncommitted UCI deltas. */
    if (uci_load(ctx, path, &package) != UCI_OK) {
        uci_perror(ctx, path);
        uci_free_context(ctx);
        return -1;
    }

    struct uci_element *item;
    uci_foreach_element(&package->sections, item) {
        struct uci_section *section = uci_to_section(item);
        if (strcmp(section->type, "screen") == 0 && strcmp(item->name, "main") == 0)
            read_screen_section(section);
        else if (strcmp(section->type, "page") == 0)
            read_page_section(section);
        else if (strcmp(section->type, "traffic") == 0 && strcmp(item->name, "settings") == 0)
            read_traffic_section(section);
    }
    uci_free_context(ctx);

    if (!g_screen_config.traffic.interface_count) {
        static const char *const defaults[] = {"eth1", "wwan", "wan", "pppoe"};
        for (size_t i = 0; i < sizeof(defaults) / sizeof(defaults[0]); i++)
            add_interface(&g_screen_config.traffic, defaults[i]);
    }
    recalculate_page_order();
    return 0;
}

bool clear_traffic_reset(void)
{
    struct uci_context *ctx = uci_alloc_context();
    if (!ctx)
        return false;
    struct uci_ptr ptr;
    char setting[] = "xgp_screen.settings.reset=0";
    const bool cleared = uci_lookup_ptr(ctx, &ptr, setting, false) == UCI_OK &&
                         uci_set(ctx, &ptr) == UCI_OK && uci_commit(ctx, &ptr.p, false) == UCI_OK;
    if (!cleared)
        uci_perror(ctx, "clear traffic reset");
    uci_free_context(ctx);
    return cleared;
}
