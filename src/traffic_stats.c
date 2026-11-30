// SPDX-License-Identifier: GPL-3.0-or-later
#define _XOPEN_SOURCE 700
#include "traffic_stats.h"

#include <ctype.h>
#include <errno.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SAVE_INTERVAL_MS (5U * 60U * 1000U)

struct traffic_interface {
    char name[IF_NAMESIZE];
    unsigned int index;
    unsigned long long rx, tx;
    struct traffic_interface *next;
};

static bool matches_interface(const traffic_config_t *config, const char *name)
{
    for (int i = 0; i < config->interface_count; ++i) {
        const char *prefix = config->interfaces[i];
        if (strncmp(name, prefix, strlen(prefix)) == 0)
            return true;
    }
    return false;
}

static void discard_unmonitored(traffic_stats_t *stats, const traffic_config_t *config)
{
    struct traffic_interface **link = &stats->interfaces;
    while (*link) {
        struct traffic_interface *iface = *link;
        if (config && matches_interface(config, iface->name)) {
            link = &iface->next;
        } else {
            *link = iface->next;
            free(iface);
        }
    }
}

void traffic_stats_clear_baselines(traffic_stats_t *stats)
{
    discard_unmonitored(stats, NULL);
}

void traffic_stats_reset(traffic_stats_t *stats)
{
    traffic_stats_clear_baselines(stats);
    stats->totals = (traffic_totals_t){0};
    stats->dirty = true;
}

static int record_interface(traffic_stats_t *stats, const char *name,
                            unsigned long long rx, unsigned long long tx)
{
    unsigned int index = if_nametoindex(name);
    struct traffic_interface *iface = stats->interfaces;
    while (iface && strcmp(iface->name, name) != 0)
        iface = iface->next;

    if (!iface) {
        iface = malloc(sizeof(*iface));
        if (!iface)
            return -1;
        strcpy(iface->name, name);
        iface->next = stats->interfaces;
        stats->interfaces = iface;
    } else {
        // A recreated netdevice can already have a larger counter than its predecessor.
        bool recreated = index && iface->index && index != iface->index;
        unsigned long long rx_delta = recreated || rx < iface->rx ? rx : rx - iface->rx;
        unsigned long long tx_delta = recreated || tx < iface->tx ? tx : tx - iface->tx;
        stats->totals.rx_bytes += rx_delta;
        stats->totals.tx_bytes += tx_delta;
        stats->totals.today_rx_bytes += rx_delta;
        stats->totals.today_tx_bytes += tx_delta;
        if (rx_delta || tx_delta)
            stats->dirty = true;
    }
    iface->rx = rx;
    iface->tx = tx;
    iface->index = index;
    return 0;
}

int traffic_stats_sample(traffic_stats_t *stats, const traffic_config_t *config,
                         const char *devices_path, time_t now)
{
    struct tm local;
    char date[sizeof(stats->totals.date)];
    if (!localtime_r(&now, &local) || !strftime(date, sizeof(date), "%Y-%m-%d", &local))
        return -1;

    if (strcmp(stats->totals.date, date) != 0) {
        // Charge the interval spanning midnight to the day on which it was sampled.
        strcpy(stats->totals.date, date);
        stats->totals.today_rx_bytes = 0;
        stats->totals.today_tx_bytes = 0;
        stats->dirty = true;
    }

    discard_unmonitored(stats, config);
    FILE *file = fopen(devices_path, "r");
    if (!file)
        return -1;
    char line[512];
    int result = 0;
    while (fgets(line, sizeof(line), file)) {
        char name[IF_NAMESIZE];
        unsigned long long rx, tx;
        if (sscanf(line, " %15[^:]:%llu %*s %*s %*s %*s %*s %*s %*s %llu", name, &rx, &tx) == 3 &&
            matches_interface(config, name) && record_interface(stats, name, rx, tx) < 0) {
            result = -1;
            break;
        }
    }
    if (ferror(file))
        result = -1;
    fclose(file);
    return result;
}

static bool parse_totals(char *line, traffic_totals_t *totals)
{
    unsigned long long *fields[] = { &totals->rx_bytes, &totals->tx_bytes,
                                     &totals->today_rx_bytes, &totals->today_tx_bytes };
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        line += strspn(line, " \t");
        if (!isdigit((unsigned char)*line))
            return false;
        errno = 0;
        *fields[i] = strtoull(line, &line, 10);
        if (errno == ERANGE || !isspace((unsigned char)*line))
            return false;
    }
    line += strspn(line, " \t");
    struct tm date = {0};
    char *end = strptime(line, "%Y-%m-%d", &date);
    if (!end || end - line != 10 || end[strspn(end, " \t\r\n")] != '\0')
        return false;
    memcpy(totals->date, line, 10);
    totals->date[10] = '\0';
    return true;
}

int traffic_stats_load(traffic_stats_t *stats, const char *path, uint32_t now_ms)
{
    stats->last_save_ms = now_ms;
    FILE *file = fopen(path, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    traffic_totals_t totals = {0};
    char line[128];
    bool valid = fgets(line, sizeof(line), file) && parse_totals(line, &totals);
    int result = ferror(file) ? -1 : 0;
    fclose(file);
    if (valid)
        stats->totals = totals;
    else if (result == 0) {
        stats->totals = (traffic_totals_t){0};
        fprintf(stderr, "Invalid traffic statistics in %s; starting from zero\n", path);
    }
    return result;
}

int traffic_stats_save(traffic_stats_t *stats, const char *path, uint32_t now_ms, bool force)
{
    if (!stats->dirty || (!force && now_ms - stats->last_save_ms < SAVE_INTERVAL_MS))
        return 0;
    stats->last_save_ms = now_ms;

    char temporary[strlen(path) + sizeof(".XXXXXX")];
    snprintf(temporary, sizeof(temporary), "%s.XXXXXX", path);
    int fd = mkstemp(temporary);
    if (fd < 0)
        return -1;
    const traffic_totals_t *totals = &stats->totals;
    int result = dprintf(fd, "%llu %llu %llu %llu %s\n", totals->rx_bytes, totals->tx_bytes,
                         totals->today_rx_bytes, totals->today_tx_bytes, totals->date);
    if (result >= 0)
        result = fsync(fd);
    if (close(fd) < 0)
        result = -1;
    if (result == 0)
        result = rename(temporary, path);
    if (result < 0) {
        int error = errno;
        unlink(temporary);
        errno = error;
        return -1;
    }
    stats->dirty = false;
    return 0;
}
