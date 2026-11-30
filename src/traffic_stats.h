// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TRAFFIC_STATS_H
#define TRAFFIC_STATS_H

#include "screen_config.h"
#include <stdint.h>
#include <time.h>

typedef struct {
    unsigned long long rx_bytes, tx_bytes;
    unsigned long long today_rx_bytes, today_tx_bytes;
    char date[11];
} traffic_totals_t;

typedef struct {
    traffic_totals_t totals;
    struct traffic_interface *interfaces;
    uint32_t last_save_ms;
    bool dirty;
} traffic_stats_t;

int traffic_stats_load(traffic_stats_t *stats, const char *path, uint32_t now_ms);
int traffic_stats_sample(traffic_stats_t *stats, const traffic_config_t *config,
                         const char *devices_path, time_t now);
int traffic_stats_save(traffic_stats_t *stats, const char *path, uint32_t now_ms, bool force);
void traffic_stats_reset(traffic_stats_t *stats);
void traffic_stats_clear_baselines(traffic_stats_t *stats);

#endif
