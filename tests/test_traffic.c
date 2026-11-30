// SPDX-License-Identifier: GPL-3.0-or-later
#include "traffic_stats.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define NETDEV(name, rx, tx) " " name ": " #rx " 0 0 0 0 0 0 0 " #tx " 0 0 0 0 0 0 0\n"

static void write_file(const char *path, const char *contents)
{
    FILE *file = fopen(path, "w");
    assert(file && fputs(contents, file) >= 0);
    assert(fclose(file) == 0);
}

static void check_totals(const traffic_stats_t *stats, unsigned long long rx,
                         unsigned long long tx, unsigned long long today_rx,
                         unsigned long long today_tx)
{
    assert(stats->totals.rx_bytes == rx && stats->totals.tx_bytes == tx);
    assert(stats->totals.today_rx_bytes == today_rx && stats->totals.today_tx_bytes == today_tx);
}

int main(void)
{
    char proc[] = "/tmp/xgp-test-netdev-XXXXXX";
    char state[] = "/tmp/xgp-test-stats-XXXXXX";
    int proc_fd = mkstemp(proc), state_fd = mkstemp(state);
    assert(proc_fd >= 0 && state_fd >= 0);
    close(proc_fd);
    close(state_fd);
    setenv("TZ", "UTC0", 1);
    tzset();
    const time_t before_midnight = 86399, after_midnight = 86400;

    traffic_config_t config = {.interfaces = {"eth0", "wwan", "wwan0"}, .interface_count = 3};
    traffic_stats_t stats = {0};
    struct stat original, current;
    write_file(state, "900 800 20 10 1970-01-01\n");
    assert(stat(state, &original) == 0);
    assert(traffic_stats_load(&stats, state, 0) == 0);
    check_totals(&stats, 900, 800, 20, 10);

    write_file(proc, NETDEV("eth0", 100, 50) NETDEV("wwan0", 1000, 800));
    assert(traffic_stats_sample(&stats, &config, proc, before_midnight) == 0);
    write_file(proc, NETDEV("eth0", 110, 52) NETDEV("wwan0", 1010, 820));
    assert(traffic_stats_sample(&stats, &config, proc, before_midnight) == 0);
    check_totals(&stats, 920, 822, 40, 32);
    write_file(proc, NETDEV("eth0", 120, 54));
    assert(traffic_stats_sample(&stats, &config, proc, before_midnight) == 0);
    check_totals(&stats, 930, 824, 50, 34);
    write_file(proc, NETDEV("eth0", 130, 56) NETDEV("wwan0", 1040, 830));
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    check_totals(&stats, 970, 836, 40, 12);
    assert(strcmp(stats.totals.date, "1970-01-02") == 0);

    // RX reset independently of TX. Explicit configuration includes eth0.
    write_file(proc, NETDEV("eth0", 7, 62) NETDEV("wwan0", 1042, 840));
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    check_totals(&stats, 979, 852, 49, 28);

    assert(traffic_stats_save(&stats, state, 299999, false) == 0);
    assert(stat(state, &current) == 0 && original.st_ino == current.st_ino);
    assert(traffic_stats_save(&stats, state, 300000, false) == 0);
    assert(stat(state, &current) == 0 && original.st_ino != current.st_ino);
    traffic_stats_t restored = {0};
    assert(traffic_stats_load(&restored, state, 0) == 0);
    check_totals(&restored, 979, 852, 49, 28);
    original = current;
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    assert(traffic_stats_save(&stats, state, 600000, true) == 0);
    assert(stat(state, &current) == 0 && original.st_ino == current.st_ino);

    traffic_stats_reset(&stats);
    write_file(proc, NETDEV("eth0", 107, 162));
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    check_totals(&stats, 0, 0, 0, 0);
    assert(traffic_stats_save(&stats, state, 600001, true) == 0);
    assert(traffic_stats_load(&restored, state, 0) == 0);
    check_totals(&restored, 0, 0, 0, 0);
    write_file(proc, NETDEV("eth0", 110, 166));
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    check_totals(&stats, 3, 4, 3, 4);

    // Re-adding a removed prefix establishes a new baseline.
    config.interface_count = 0;
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    config.interface_count = 1;
    write_file(proc, NETDEV("eth0", 999, 777));
    assert(traffic_stats_sample(&stats, &config, proc, after_midnight) == 0);
    check_totals(&stats, 3, 4, 3, 4);
    assert(traffic_stats_save(&stats, state, 600010, true) == 0);
    assert(traffic_stats_load(&restored, state, 0) == 0);
    check_totals(&restored, 3, 4, 3, 4);

    const char *invalid[] = {"900 800 20", "900 -1 20 10 1970-01-01", "900 800 20 10 invalid"};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        write_file(state, invalid[i]);
        traffic_stats_t fresh = {0};
        assert(traffic_stats_load(&fresh, state, 0) == 0);
        check_totals(&fresh, 0, 0, 0, 0);
    }

    traffic_stats_clear_baselines(&stats);
    unlink(proc);
    unlink(state);
    puts("traffic statistics: passed");
    return 0;
}
