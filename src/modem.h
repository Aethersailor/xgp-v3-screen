// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef XGP_MODEM_H
#define XGP_MODEM_H

#include <stdint.h>

void modem_poll(uint32_t now, const char *script);
void modem_stop(void);
void modem_info_page_init(void);
void modem_signal_page_init(void);

#endif
