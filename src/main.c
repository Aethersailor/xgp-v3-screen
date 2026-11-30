// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 zzzz0317

#include "lvgl/lvgl.h"
// #include "lvgl/demos/lv_demos.h"
#include "ui/ui.h"
#include "screen_config.h"
#include "screen_manager.h"
#include "temperature_page.h"
#include "gc9307_spi.h"
#include "modem.h"
#include "system_metrics.h"
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>

#include <sys/ioctl.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <netinet/in.h>

#define UNKNOWN_VALUE_REPLACE_STRING "未知"
#define UNKNOWN_IP_REPLACE_STRING "无IP地址或接口不存在"
#define DEFAULT_VALUE_SIZE 64
#define MAX_ENV_LINE_LENGTH 128

#define MAX_IFACE_NAME_LEN 16
#define MAX_IP_ADDR_LEN 16

static volatile sig_atomic_t stop_requested;

static void request_stop(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static uint32_t monotonic_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint32_t)((uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

static void apply_frame_rate_limit(void)
{
    const uint32_t fps = g_screen_config.max_fps;
    const uint32_t period_ms = (1000 + fps - 1) / fps;
    lv_timer_set_period(lv_display_get_refr_timer(lv_display_get_default()), period_ms);
    // Advance animations between display refreshes so the two timers don't skip a frame in phase.
    lv_timer_set_period(lv_anim_get_timer(), period_ms / 2);
}

bool extract_env_value(const char *line, const char *key, char *value, size_t value_size)
{
    size_t key_len = strlen(key);
    if (strncmp(line, key, key_len) != 0)
    {
        return false;
    }

    const char *equal_sign = strchr(line, '=');
    if (equal_sign == NULL)
    {
        return false;
    }

    const char *value_start = equal_sign + 1;

    if (*value_start == '"')
    {
        value_start++;
        const char *value_end = strchr(value_start, '"');
        if (value_end == NULL)
        {
            return false;
        }
        size_t value_len = value_end - value_start;
        if (value_len >= value_size)
        {
            value_len = value_size - 1;
        }
        strncpy(value, value_start, value_len);
        value[value_len] = '\0';
    }
    else if (*value_start == '\'')
    {
        value_start++;
        const char *value_end = strchr(value_start, '\'');
        if (value_end == NULL)
        {
            return false;
        }
        size_t value_len = value_end - value_start;
        if (value_len >= value_size)
        {
            value_len = value_size - 1;
        }
        strncpy(value, value_start, value_len);
        value[value_len] = '\0';
    }
    else
    {
        size_t value_len = strlen(value_start);
        if (value_len >= value_size)
        {
            value_len = value_size - 1;
        }
        strncpy(value, value_start, value_len);
        value[value_len] = '\0';
    }

    return true;
}

int read_os_release(char *pretty_name, size_t pretty_name_size,
                    char *build_id, size_t build_id_size)
{
    FILE *file = fopen("/etc/openwrt_release", "r");
    if (file == NULL)
    {
        return -1;
    }

    bool found_pretty_name = false;
    bool found_build_id = false;
    char line[MAX_ENV_LINE_LENGTH];

    while (fgets(line, sizeof(line), file) != NULL)
    {
        line[strcspn(line, "\n")] = '\0';

        if (!found_pretty_name)
        {
            found_pretty_name = extract_env_value(line, "DISTRIB_DESCRIPTION",
                                                  pretty_name, pretty_name_size);
        }

        if (!found_build_id)
        {
            found_build_id = extract_env_value(line, "DISTRIB_REVISION",
                                               build_id, build_id_size);
        }

        if (found_pretty_name && found_build_id)
        {
            break;
        }
    }

    fclose(file);

    if (!found_pretty_name)
    {
        strncpy(pretty_name, UNKNOWN_VALUE_REPLACE_STRING, pretty_name_size);
    }

    if (!found_build_id)
    {
        strncpy(build_id, UNKNOWN_VALUE_REPLACE_STRING, build_id_size);
    }

    return 0;
}

int get_interface_ipv4_address(const char *iface_name, char *ip_addr, size_t ip_addr_len)
{
    int sockfd;
    struct ifreq ifr;
    struct sockaddr_in *sin;

    if (iface_name == NULL || iface_name[0] == '\0' ||
        ip_addr == NULL || ip_addr_len < MAX_IP_ADDR_LEN)
    {
        return -1;
    }

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0)
    {
        perror("socket");
        return -1;
    }

    strncpy(ifr.ifr_name, iface_name, IFNAMSIZ - 1);
    ifr.ifr_name[IFNAMSIZ - 1] = '\0';

    if (ioctl(sockfd, SIOCGIFADDR, &ifr) == -1)
    {
        close(sockfd);
        return -1; // 接口不存在或没有IP地址
    }

    sin = (struct sockaddr_in *)&ifr.ifr_addr;
    const char *ip = inet_ntoa(sin->sin_addr);

    if (ip != NULL)
    {
        strncpy(ip_addr, ip, ip_addr_len - 1);
        ip_addr[ip_addr_len - 1] = '\0';
        close(sockfd);
        return 0;
    }

    close(sockfd);
    return -1;
}

int get_first_wwan_ipv4_address(char *ip_addr, size_t ip_addr_len)
{
    struct if_nameindex *if_ni, *if_entry;

    if_ni = if_nameindex();
    if (if_ni == NULL)
    {
        perror("if_nameindex");
        return -1;
    }

    for (if_entry = if_ni; if_entry->if_index != 0; if_entry++)
    {
        // 检查是否是wwan接口 (wwan0, wwan1, wwan2等)
        // 或者是rmnet_mhi接口 (rmnet_mhi0.1等，用于高通模组)
        if (strncmp(if_entry->if_name, "wwan", 4) == 0 ||
            strncmp(if_entry->if_name, "rmnet_mhi", 9) == 0)
        {
            if (get_interface_ipv4_address(if_entry->if_name, ip_addr, ip_addr_len) == 0)
            {
                if_freenameindex(if_ni);
                return 0; // 成功找到wwan接口并获取IP
            }
        }
    }

    if_freenameindex(if_ni);
    return -1; // 没有找到有IP的wwan接口
}

static char wan_ip[INET_ADDRSTRLEN + 1];
static char lan_device[IFNAMSIZ + 1];
static char modem_device[IFNAMSIZ + 1];

static void update_network_devices(void)
{
    wan_ip[0] = '\0';
    lan_device[0] = '\0';
    modem_device[0] = '\0';
    FILE *fp = popen("/usr/zz/network_devices.sh", "r");
    if (fp == NULL)
    {
        return;
    }
    if (fgets(lan_device, sizeof(lan_device), fp) != NULL)
    {
        lan_device[strcspn(lan_device, "\n")] = '\0';
    }
    if (fgets(modem_device, sizeof(modem_device), fp) != NULL)
    {
        modem_device[strcspn(modem_device, "\n")] = '\0';
    }
    if (fgets(wan_ip, sizeof(wan_ip), fp) != NULL)
        wan_ip[strcspn(wan_ip, "\n")] = '\0';
    pclose(fp);
}

static int count_arp_online(const char *device)
{
    char line[256];
    int count = 0;

    FILE *fp = fopen("/proc/net/arp", "r");
    if (fp == NULL)
    {
        return -1;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        unsigned int flags;
        char entry_device[IFNAMSIZ];
        if (sscanf(line, "%*s %*s %x %*s %*s %15s", &flags, entry_device) == 2 &&
            flags == 0x2 && strcmp(entry_device, device) == 0)
        {
            count++;
        }
    }

    fclose(fp);
    return count;
}

static char buf_hostname[DEFAULT_VALUE_SIZE];
static char buf_sys_version[DEFAULT_VALUE_SIZE];
static char buf_build_id[DEFAULT_VALUE_SIZE];
static char buf_kernel_version[DEFAULT_VALUE_SIZE];
static char buf_load_avg[DEFAULT_VALUE_SIZE];
static char buf_memory[DEFAULT_VALUE_SIZE];
static char buf_uptime[DEFAULT_VALUE_SIZE];
static char buf_local_time[DEFAULT_VALUE_SIZE];
static char buf_modem_ip[DEFAULT_VALUE_SIZE];
static char buf_lan_ip[DEFAULT_VALUE_SIZE];
static char buf_active_connect[DEFAULT_VALUE_SIZE];
static char buf_arp_count[DEFAULT_VALUE_SIZE];

static void update_static_value(void)
{
    struct utsname info;
    if (uname(&info) == -1)
    {
        strcpy(buf_kernel_version, UNKNOWN_VALUE_REPLACE_STRING);
    }
    else
    {
        snprintf(buf_kernel_version, sizeof(buf_kernel_version), "%.*s", (int)sizeof(buf_kernel_version) - 1, info.release);
    }
}

static void update_screen_data(void)
{
    if (ui_valHostname != NULL)
    {
        if (gethostname(buf_hostname, DEFAULT_VALUE_SIZE))
        {
            strcpy(buf_hostname, UNKNOWN_VALUE_REPLACE_STRING);
        }
        lv_label_set_text(ui_valHostname, buf_hostname);
    }
    if (ui_valSysVersion != NULL && ui_valBuildId != NULL)
    {
        read_os_release(buf_sys_version, DEFAULT_VALUE_SIZE, buf_build_id, DEFAULT_VALUE_SIZE);
        lv_label_set_text(ui_valSysVersion, buf_sys_version);
        lv_label_set_text(ui_valBuildId, buf_build_id);
    }
    if (ui_valKernelVersion != NULL)
    {
        lv_label_set_text(ui_valKernelVersion, buf_kernel_version);
    }
    if (ui_valLoadAvg != NULL)
    {
        format_load_average("/proc/loadavg", buf_load_avg, sizeof(buf_load_avg));
        lv_label_set_text(ui_valLoadAvg, buf_load_avg);
    }
    if (ui_valMemory != NULL)
    {
        format_memory_usage("/proc/meminfo", buf_memory, sizeof(buf_memory));
        lv_label_set_text(ui_valMemory, buf_memory);
    }
    if (ui_valUptime != NULL)
    {
        struct sysinfo info;
        if (sysinfo(&info) == 0)
        {
            long uptime = info.uptime;
            int days = uptime / (24 * 3600);
            uptime %= (24 * 3600);
            int hours = uptime / 3600;
            uptime %= 3600;
            int minutes = uptime / 60;
            int seconds = uptime % 60;
            snprintf(buf_uptime, DEFAULT_VALUE_SIZE, "%d 天 %d 小时 %d 分 %d 秒",
                     days, hours, minutes, seconds);
            lv_label_set_text(ui_valUptime, buf_uptime);
        }
        else
        {
            lv_label_set_text(ui_valUptime, UNKNOWN_VALUE_REPLACE_STRING);
        }
    }
    if (ui_valLocalTime != NULL)
    {
        time_t raw_time;
        struct tm *time_info;
        time(&raw_time);
        time_info = localtime(&raw_time);
        strftime(buf_local_time, sizeof(buf_local_time), "%Y-%m-%d %H:%M:%S", time_info);
        lv_label_set_text(ui_valLocalTime, buf_local_time);
    }
    if (ui_valModemIp != NULL)
    {
        if (get_interface_ipv4_address(modem_device, buf_modem_ip, sizeof(buf_modem_ip)) == 0 ||
            get_first_wwan_ipv4_address(buf_modem_ip, sizeof(buf_modem_ip)) == 0)
        {
            lv_label_set_text(ui_valModemIp, buf_modem_ip);
        }
        else
        {
            lv_label_set_text(ui_valModemIp, UNKNOWN_IP_REPLACE_STRING);
        }
    }
    if (ui_valWanIp != NULL)
    {
        lv_label_set_text(ui_valWanIp, wan_ip[0] ? wan_ip : UNKNOWN_IP_REPLACE_STRING);
    }
    if (ui_valLanIp != NULL)
    {
        if (get_interface_ipv4_address(lan_device, buf_lan_ip, sizeof(buf_lan_ip)) == 0)
        {
            lv_label_set_text(ui_valLanIp, buf_lan_ip);
        }
        else
        {
            lv_label_set_text(ui_valLanIp, UNKNOWN_IP_REPLACE_STRING);
        }
    }
    if (ui_valActiveConnect != NULL && lv_screen_active() == ui_NetworkInfo)
    {
        format_conntrack_count("/proc/sys/net/netfilter/nf_conntrack_count", buf_active_connect, sizeof(buf_active_connect));
        lv_label_set_text(ui_valActiveConnect, buf_active_connect);
    }
    if (ui_valArpCount != NULL)
    {
        snprintf(buf_arp_count, DEFAULT_VALUE_SIZE, "%d", count_arp_online(lan_device));
        lv_label_set_text(ui_valArpCount, buf_arp_count);
    }
}

static bool update_display_schedule(bool was_on)
{
    const bool display_on = screen_schedule_is_on(&g_screen_config.schedule, time(NULL));
    if (!display_on) {
        if (was_on) {
            gc9307_spi_blank();
            modem_stop();
            screen_manager_stop();
        }
        return false;
    }

    if (g_screen_config.pages[PAGE_NETWORK_INFO].enabled)
        update_network_devices();
    if (!was_on) {
        screen_manager_start();
        update_screen_data();
        lv_obj_invalidate(lv_screen_active());
    }
    return true;
}

int main(void)
{
    // 加载配置
    load_screen_config(CONFIG_FILE);

    // 检查是否启用
    if (!g_screen_config.enabled) {
        return 0;
    }

    if (g_screen_config.enabled_page_count == 0) {
        fprintf(stderr, "ERROR: Screen is enabled but NO pages are enabled!\n");
        return 1;
    }
    if (g_screen_config.schedule.mode == SCREEN_SCHEDULE_INVALID)
        fputs("Invalid display schedule; keeping the display off\n", stderr);

    signal(SIGTERM, request_stop);
    signal(SIGINT, request_stop);
    lv_init();
    lv_tick_set_cb(monotonic_ms);
    gc9307_spi_init(g_screen_config.backlight_percent);
    apply_frame_rate_limit();

    // 初始化UI (不使用原有的自动切换)
    ui_init_screens_only();

    // 初始化屏幕管理器
    screen_manager_init();

    update_static_value();
    bool display_on = update_display_schedule(false);

    uint32_t last_config_check = monotonic_ms();
    uint32_t last_data_update = last_config_check;

    while (!stop_requested)
    {
        const uint32_t now = monotonic_ms();

        if (now - last_config_check >= 10000)
        {
            last_config_check = now;
            load_screen_config(CONFIG_FILE);
            if (!g_screen_config.enabled || g_screen_config.enabled_page_count == 0)
                break;
            apply_frame_rate_limit();
            display_on = update_display_schedule(display_on);
            gc9307_spi_set_brightness(g_screen_config.backlight_percent);
        }

        if (!display_on) {
            sleep(1);
            continue;
        }

        const uint32_t wait_ms = lv_timer_handler();
        if (wait_ms > 0)
            usleep((wait_ms < 5 ? wait_ms : 5) * 1000);

        if (now - last_data_update >= 1000)
        {
            last_data_update = now;
            modem_poll(now, "/usr/zz/modem_info.py");
            update_screen_data();
        }
    }

    // 清理并退出
    modem_stop();
    ui_Traffic_flush();
    screen_manager_stop();
    lv_screen_load(ui____initial_actions0);
    temperature_page_destroy();
    ui_destroy();

    return 0;
}
