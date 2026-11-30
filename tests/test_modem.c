// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "modem.h"
#include "screen_config.h"
#include "ui/ui.h"

int main(int argc, char **argv)
{
    assert(argc == 2);
    lv_init();
    assert(lv_display_create(320, 240));
    ui_init_screens_only();
    modem_info_page_init();
    assert(strcmp(lv_label_get_text(ui_valModemISP), "--") == 0);
    assert(strcmp(lv_label_get_text(ui_valModemNetworkType), "--") == 0);
    ui_ModemInfo_screen_destroy();
    modem_signal_page_init();
    assert(strcmp(lv_label_get_text(ui_valModemSignalValue1), "--") == 0);
    assert(lv_bar_get_value(ui_valModemSignalBar1) == 0);

    modem_poll(0, argv[1]);
    assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
    g_screen_config.pages[PAGE_TEMPERATURE].enabled = true;
    modem_poll(0, argv[1]);
    for (int i = 0; i < 500 && strcmp(lv_label_get_text(ui_valModemSignalName1), "--") == 0; i++) {
        usleep(10000);
        modem_poll(1000, argv[1]);
    }
    assert(strcmp(lv_label_get_text(ui_valModemSignalValue1), "-80 dBm") == 0);
    assert(lv_bar_get_value(ui_valModemSignalBar1) == -80);
    modem_info_page_init();
    assert(strcmp(lv_label_get_text(ui_valModemISP), "Test carrier") == 0);
    assert(strcmp(lv_label_get_text(ui_valModemRev), "FM350:test") == 0);
    assert(strcmp(lv_label_get_text(ui_valModemCQI), "n78") == 0);

    int ready[2];
    assert(pipe(ready) == 0);
    char fd[16];
    snprintf(fd, sizeof(fd), "%d", ready[1]);
    assert(setenv("XGP_TEST_MODEM_READY_FD", fd, 1) == 0);
    modem_poll(30000, argv[1]);
    close(ready[1]);
    struct pollfd watcher = { .fd = ready[0], .events = POLLIN };
    assert(poll(&watcher, 1, 5000) == 1);
    char started;
    assert(read(ready[0], &started, 1) == 1 && started == '1');
    modem_poll(31000, argv[1]);
    assert(strcmp(lv_label_get_text(ui_valModemISP), "Test carrier") == 0);
    modem_poll(50000, argv[1]);
    assert(strcmp(lv_label_get_text(ui_valModemISP), "--") == 0);
    assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
    assert(poll(&watcher, 1, 5000) == 1 && (watcher.revents & POLLHUP));

    unsetenv("XGP_TEST_MODEM_READY_FD");
    modem_poll(60000, argv[1]);
    modem_stop();
    assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);
    close(ready[0]);
    return 0;
}
