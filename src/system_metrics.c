// SPDX-License-Identifier: GPL-3.0-or-later
#include "system_metrics.h"
#include <stdio.h>

void format_load_average(const char *path, char *text, size_t size)
{
    FILE *fp = fopen(path, "r");
    double one, five, fifteen;
    if (fp && fscanf(fp, "%lf %lf %lf", &one, &five, &fifteen) == 3)
        snprintf(text, size, "%.2f / %.2f / %.2f", one, five, fifteen);
    else
        snprintf(text, size, "--");
    if (fp)
        fclose(fp);
}

static void format_memory_kb(long kb, char *text, size_t size)
{
    if (kb >= 1024 * 1024)
        snprintf(text, size, "%.2fG", kb / (1024.0 * 1024.0));
    else
        snprintf(text, size, "%.2fM", kb / 1024.0);
}

void format_memory_usage(const char *path, char *text, size_t size)
{
    long total = 0, available = -1;
    FILE *fp = fopen(path, "r");
    if (fp) {
        char line[128];
        while ((total == 0 || available < 0) && fgets(line, sizeof(line), fp)) {
            if (sscanf(line, "MemTotal: %ld", &total) != 1)
                sscanf(line, "MemAvailable: %ld", &available);
        }
        fclose(fp);
    }

    if (total <= 0 || available < 0 || available > total) {
        snprintf(text, size, "--");
        return;
    }
    char used_text[24], total_text[24];
    format_memory_kb(total - available, used_text, sizeof(used_text));
    format_memory_kb(total, total_text, sizeof(total_text));
    snprintf(text, size, "%s / %s (%.0f%%)", used_text, total_text, 100.0 * (total - available) / total);
}

void format_conntrack_count(const char *path, char *text, size_t size)
{
    FILE *fp = fopen(path, "r");
    unsigned int count;
    if (fp && fscanf(fp, "%u", &count) == 1)
        snprintf(text, size, "%u", count);
    else
        snprintf(text, size, "--");
    if (fp)
        fclose(fp);
}
