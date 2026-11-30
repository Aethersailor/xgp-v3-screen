// SPDX-License-Identifier: GPL-3.0-or-later
#include "modem.h"
#include "screen_config.h"
#include "temperature_page.h"
#include "ui/ui.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MODEM_INTERVAL_MS 30000
#define MODEM_TIMEOUT_MS 20000

static struct {
    char key[32];
    char value[128];
} fields[32];
static size_t field_count;
static pid_t collector;
static FILE *output;
static uint32_t last_start;
static bool started;

static const char *field(const char *key)
{
    for (size_t i = 0; i < field_count; i++)
        if (strcmp(fields[i].key, key) == 0)
            return fields[i].value;
    return "--";
}

static void render_info(void)
{
    const char *band = field("band");
    const bool show_band = strcmp(band, "--") != 0;
    lv_label_set_text(ui_valModemRev, field("revision"));
    lv_label_set_text(ui_valModemTempature, field("temperature"));
    lv_label_set_text(ui_valModemVoltage, field("voltage"));
    lv_label_set_text(ui_valModemISP, field("isp"));
    lv_label_set_text(ui_valModemNetworkType, field("networkmode"));
    lv_label_set_text_static(ui_txtModemCQI, show_band ? "频段: " : "CQI: ");
    lv_label_set_text(ui_valModemCQI, show_band ? band : field("cqi"));
    lv_label_set_text(ui_valModemAmbr, field("ambr"));
}

static const char *signal_field(unsigned index, const char *name)
{
    char key[32];
    snprintf(key, sizeof(key), "signal%u%s", index, name);
    return field(key);
}

static void render_signal(unsigned index, lv_obj_t *name, lv_obj_t *reading, lv_obj_t *bar)
{
    lv_label_set_text(name, signal_field(index, "name"));
    lv_label_set_text(reading, signal_field(index, "unit"));
    lv_bar_set_range(bar, atoi(signal_field(index, "min")), atoi(signal_field(index, "max")));
    lv_bar_set_value(bar, atoi(signal_field(index, "value")), LV_ANIM_OFF);
}

static void render_signals(void)
{
    render_signal(0, ui_valModemSignalName1, ui_valModemSignalValue1, ui_valModemSignalBar1);
    render_signal(1, ui_valModemSignalName2, ui_valModemSignalValue2, ui_valModemSignalBar2);
    render_signal(2, ui_valModemSignalName3, ui_valModemSignalValue3, ui_valModemSignalBar3);
}

void modem_info_page_init(void)
{
    ui_ModemInfo_screen_init();
    render_info();
}

void modem_signal_page_init(void)
{
    ui_ModemSignal_screen_init();
    render_signals();
}

static void publish_sample(bool success)
{
    char line[256];
    field_count = 0;
    if (success && fseek(output, 0, SEEK_SET) == 0) {
        while (field_count < sizeof(fields) / sizeof(fields[0]) && fgets(line, sizeof(line), output)) {
            if (sscanf(line, "%31[^:]:%127[^\r\n]", fields[field_count].key, fields[field_count].value) == 2)
                field_count++;
        }
    }
    if (ui_ModemInfo)
        render_info();
    if (ui_ModemSignal)
        render_signals();
    temperature_page_set_modem(field("temperature"));
}

static void start_collector(const char *script)
{
    // /tmp is tmpfs on OpenWrt. The anonymous file lets us wait for a complete
    // sample without ever blocking the LVGL loop on a pipe or a slow backend.
    output = tmpfile();
    if (!output) {
        perror("open modem sample");
        publish_sample(false);
        return;
    }
    collector = fork();
    if (collector == 0) {
        if (setpgid(0, 0) < 0 || dup2(fileno(output), STDOUT_FILENO) < 0)
            _exit(127);
        execl("/usr/bin/python3", "python3", script, (char *)NULL);
        _exit(127);
    }
    if (collector < 0) {
        perror("start modem collector");
        fclose(output);
        collector = 0;
        publish_sample(false);
        return;
    }
    // Establish the group in the parent as well so an immediate stop reaches it.
    setpgid(collector, collector);
}

static void cancel_collector(void)
{
    kill(-collector, SIGKILL);
    while (waitpid(collector, NULL, 0) < 0 && errno == EINTR) {}
    fclose(output);
    collector = 0;
}

void modem_stop(void)
{
    if (collector)
        cancel_collector();
    started = false;
}

void modem_poll(uint32_t now, const char *script)
{
    if (!g_screen_config.pages[PAGE_MODEM_INFO].enabled &&
        !g_screen_config.pages[PAGE_MODEM_SIGNAL].enabled &&
        !g_screen_config.pages[PAGE_TEMPERATURE].enabled) {
        modem_stop();
        return;
    }
    if (collector) {
        int status;
        pid_t done = waitpid(collector, &status, WNOHANG);
        if (done < 0 && errno == EINTR)
            return;
        if (done == 0) {
            if (now - last_start >= MODEM_TIMEOUT_MS) {
                cancel_collector();
                publish_sample(false);
            }
            return;
        }
        publish_sample(done > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0);
        fclose(output);
        collector = 0;
    }
    if (!started || now - last_start >= MODEM_INTERVAL_MS) {
        started = true;
        last_start = now;
        start_collector(script);
    }
}
