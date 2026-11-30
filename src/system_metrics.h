// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef XGP_SYSTEM_METRICS_H
#define XGP_SYSTEM_METRICS_H

#include <stddef.h>

void format_load_average(const char *path, char *text, size_t size);
void format_memory_usage(const char *path, char *text, size_t size);
void format_conntrack_count(const char *path, char *text, size_t size);

#endif
