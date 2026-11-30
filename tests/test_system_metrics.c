// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "system_metrics.h"

int main(void)
{
    char path[] = "/tmp/xgp-metrics-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    FILE *fp = fdopen(fd, "w");
    assert(fp);
    fputs("MemTotal: 2097152 kB\nMemFree: 128 kB\nMemAvailable: 524288 kB\n", fp);
    assert(fclose(fp) == 0);

    char text[64];
    format_memory_usage(path, text, sizeof(text));
    assert(strcmp(text, "1.50G / 2.00G (75%)") == 0);
    fp = fopen(path, "w");
    assert(fp);
    fputs("0.10 0.20 0.30 1/35 123\n", fp);
    assert(fclose(fp) == 0);
    format_load_average(path, text, sizeof(text));
    assert(strcmp(text, "0.10 / 0.20 / 0.30") == 0);
    fp = fopen(path, "w");
    assert(fp);
    fputs("1234\n", fp);
    assert(fclose(fp) == 0);
    format_conntrack_count(path, text, sizeof(text));
    assert(strcmp(text, "1234") == 0);

    assert(unlink(path) == 0);
    format_memory_usage(path, text, sizeof(text));
    assert(strcmp(text, "--") == 0);
    format_load_average(path, text, sizeof(text));
    assert(strcmp(text, "--") == 0);
    format_conntrack_count(path, text, sizeof(text));
    assert(strcmp(text, "--") == 0);
    return 0;
}
