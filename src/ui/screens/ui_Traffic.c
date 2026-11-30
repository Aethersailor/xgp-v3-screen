// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 zzzz0317

#include "ui_Traffic.h"
#include "../ui_helpers.h"
#include "../../traffic_stats.h"
#include <stdio.h>

#define TRAFFIC_STATE_FILE "/etc/xgp_screen_traffic.dat"

static traffic_stats_t traffic;
static bool loaded;
static bool reset_saved;

lv_obj_t * ui_Traffic;
lv_obj_t * ui_txtTraffic1;
static lv_obj_t * ui_headerTraffic;
static lv_obj_t * ui_txtTraffic;
static lv_obj_t * ui_txtTodayRx;
static lv_obj_t * ui_valTodayRx;
static lv_obj_t * ui_txtTodayTx;
static lv_obj_t * ui_valTodayTx;
static lv_obj_t * ui_txtTotalRx;
static lv_obj_t * ui_valTotalRx;
static lv_obj_t * ui_txtTotalTx;
static lv_obj_t * ui_valTotalTx;

// 格式化流量显示
static void format_traffic(unsigned long long bytes, char *buffer, size_t size)
{
    if (bytes < 1024) {
        snprintf(buffer, size, "%llu B", bytes);
    } else if (bytes < 1024 * 1024) {
        snprintf(buffer, size, "%.2f KB", bytes / 1024.0);
    } else if (bytes < 1024 * 1024 * 1024) {
        snprintf(buffer, size, "%.2f MB", bytes / (1024.0 * 1024.0));
    } else {
        snprintf(buffer, size, "%.2f GB", bytes / (1024.0 * 1024.0 * 1024.0));
    }
}

void ui_Traffic_flush(void)
{
    if (traffic_stats_save(&traffic, TRAFFIC_STATE_FILE, lv_tick_get(), true) < 0)
        perror("save traffic statistics");
    traffic_stats_clear_baselines(&traffic);
}

static void update_traffic_display(void)
{
    uint32_t now_ms = lv_tick_get();
    if (!loaded) {
        if (traffic_stats_load(&traffic, TRAFFIC_STATE_FILE, now_ms) < 0) {
            perror("load traffic statistics");
            return;
        }
        loaded = true;
    }

    traffic_config_t *config = &g_screen_config.traffic;
    if (!config->reset_flag)
        reset_saved = false;
    bool reset = config->reset_flag && !reset_saved;
    if (reset)
        traffic_stats_reset(&traffic);
    if (traffic_stats_sample(&traffic, config, "/proc/net/dev", time(NULL)) < 0)
        perror("sample traffic statistics");
    if (traffic_stats_save(&traffic, TRAFFIC_STATE_FILE, now_ms, reset) < 0)
        perror("save traffic statistics");
    else if (config->reset_flag) {
        // Retry UCI acknowledgement without discarding traffic since the saved reset.
        reset_saved = !clear_traffic_reset();
        config->reset_flag = reset_saved;
    }

    const traffic_totals_t *stats = &traffic.totals;
    char buffer[64];

    // 更新显示
    format_traffic(stats->today_rx_bytes, buffer, sizeof(buffer));
    lv_label_set_text(ui_valTodayRx, buffer);
    
    format_traffic(stats->today_tx_bytes, buffer, sizeof(buffer));
    lv_label_set_text(ui_valTodayTx, buffer);
    
    format_traffic(stats->rx_bytes, buffer, sizeof(buffer));
    lv_label_set_text(ui_valTotalRx, buffer);
    
    format_traffic(stats->tx_bytes, buffer, sizeof(buffer));
    lv_label_set_text(ui_valTotalTx, buffer);
}

// 定时器回调函数
static void traffic_timer_cb(lv_timer_t *timer)
{
    update_traffic_display();
}

void ui_Traffic_screen_init(void)
{
    ui_Traffic = lv_obj_create(NULL);
    lv_obj_remove_flag(ui_Traffic, LV_OBJ_FLAG_SCROLLABLE);

    // 头部容器
    ui_headerTraffic = lv_obj_create(ui_Traffic);
    lv_obj_set_width(ui_headerTraffic, 320);
    lv_obj_set_height(ui_headerTraffic, 30);
    lv_obj_set_x(ui_headerTraffic, 0);
    lv_obj_set_y(ui_headerTraffic, -70);
    lv_obj_set_align(ui_headerTraffic, LV_ALIGN_CENTER);
    lv_obj_remove_flag(ui_headerTraffic, LV_OBJ_FLAG_SCROLLABLE);

    // 标题
    ui_txtTraffic = lv_label_create(ui_headerTraffic);
    lv_obj_set_width(ui_txtTraffic, lv_pct(100));
    lv_obj_set_height(ui_txtTraffic, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_txtTraffic, LV_ALIGN_CENTER);
    lv_label_set_text(ui_txtTraffic, "流量统计");
    ui_object_set_themeable_style_property(ui_txtTraffic, LV_PART_MAIN | LV_STATE_DEFAULT, LV_STYLE_TEXT_COLOR,
                                           _ui_theme_color_default);
    ui_object_set_themeable_style_property(ui_txtTraffic, LV_PART_MAIN | LV_STATE_DEFAULT, LV_STYLE_TEXT_OPA,
                                           _ui_theme_alpha_default);
    lv_obj_set_style_text_align(ui_txtTraffic, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_txtTraffic, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 页码
    ui_txtTraffic1 = lv_label_create(ui_headerTraffic);
    lv_obj_set_width(ui_txtTraffic1, lv_pct(100));
    lv_obj_set_height(ui_txtTraffic1, LV_SIZE_CONTENT);
    lv_obj_set_align(ui_txtTraffic1, LV_ALIGN_CENTER);
    lv_label_set_text(ui_txtTraffic1, "(1/6)");
    ui_object_set_themeable_style_property(ui_txtTraffic1, LV_PART_MAIN | LV_STATE_DEFAULT, LV_STYLE_TEXT_COLOR,
                                           _ui_theme_color_default);
    ui_object_set_themeable_style_property(ui_txtTraffic1, LV_PART_MAIN | LV_STATE_DEFAULT, LV_STYLE_TEXT_OPA,
                                           _ui_theme_alpha_default);
    lv_obj_set_style_text_align(ui_txtTraffic1, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_txtTraffic1, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 今日下载标签
    ui_txtTodayRx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_txtTodayRx, 100);
    lv_obj_set_height(ui_txtTodayRx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_txtTodayRx, -100);
    lv_obj_set_y(ui_txtTodayRx, -30);
    lv_obj_set_align(ui_txtTodayRx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_txtTodayRx, "今日下载: ");
    lv_obj_set_style_text_align(ui_txtTodayRx, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_txtTodayRx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 今日下载值
    ui_valTodayRx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_valTodayRx, 200);
    lv_obj_set_height(ui_valTodayRx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_valTodayRx, 50);
    lv_obj_set_y(ui_valTodayRx, -30);
    lv_obj_set_align(ui_valTodayRx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_valTodayRx, "0 B");
    lv_obj_set_style_text_font(ui_valTodayRx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 今日上传标签
    ui_txtTodayTx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_txtTodayTx, 100);
    lv_obj_set_height(ui_txtTodayTx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_txtTodayTx, -100);
    lv_obj_set_y(ui_txtTodayTx, 0);
    lv_obj_set_align(ui_txtTodayTx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_txtTodayTx, "今日上传: ");
    lv_obj_set_style_text_align(ui_txtTodayTx, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_txtTodayTx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 今日上传值
    ui_valTodayTx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_valTodayTx, 200);
    lv_obj_set_height(ui_valTodayTx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_valTodayTx, 50);
    lv_obj_set_y(ui_valTodayTx, 0);
    lv_obj_set_align(ui_valTodayTx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_valTodayTx, "0 B");
    lv_obj_set_style_text_font(ui_valTodayTx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 总下载标签
    ui_txtTotalRx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_txtTotalRx, 100);
    lv_obj_set_height(ui_txtTotalRx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_txtTotalRx, -100);
    lv_obj_set_y(ui_txtTotalRx, 30);
    lv_obj_set_align(ui_txtTotalRx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_txtTotalRx, "总下载: ");
    lv_obj_set_style_text_align(ui_txtTotalRx, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_txtTotalRx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 总下载值
    ui_valTotalRx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_valTotalRx, 200);
    lv_obj_set_height(ui_valTotalRx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_valTotalRx, 50);
    lv_obj_set_y(ui_valTotalRx, 30);
    lv_obj_set_align(ui_valTotalRx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_valTotalRx, "0 B");
    lv_obj_set_style_text_font(ui_valTotalRx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 总上传标签
    ui_txtTotalTx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_txtTotalTx, 100);
    lv_obj_set_height(ui_txtTotalTx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_txtTotalTx, -100);
    lv_obj_set_y(ui_txtTotalTx, 60);
    lv_obj_set_align(ui_txtTotalTx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_txtTotalTx, "总上传: ");
    lv_obj_set_style_text_align(ui_txtTotalTx, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_txtTotalTx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 总上传值
    ui_valTotalTx = lv_label_create(ui_Traffic);
    lv_obj_set_width(ui_valTotalTx, 200);
    lv_obj_set_height(ui_valTotalTx, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_valTotalTx, 50);
    lv_obj_set_y(ui_valTotalTx, 60);
    lv_obj_set_align(ui_valTotalTx, LV_ALIGN_CENTER);
    lv_label_set_text(ui_valTotalTx, "0 B");
    lv_obj_set_style_text_font(ui_valTotalTx, &ui_font_MiSans16, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 初始更新
    update_traffic_display();
    
    // 设置定时器，每2秒更新一次
    lv_timer_create(traffic_timer_cb, 2000, NULL);
}
