# XGP V3 Screen

面向 ImmortalWrt 的 NLnet XiGuaPi V3 板载 TFT 屏幕控制程序，提供 LuCI 配置界面。

## 项目来源

- **原始项目**由 zzzz0317 开发。[zzzz0317/xgp-v3-screen](https://github.com/zzzz0317/xgp-v3-screen)
- **带 LuCI 的社区版**是本项目的直接上游，移植以提交 `85b792d` 为基线。[junhong-l/xgp-v3-screen](https://github.com/junhong-l/xgp-v3-screen/tree/85b792d2dd224b8c45811ec260e580df51a499e7)
- **许可证** GPL-3.0

## 改造内容

### 1. 移植显示后端到 ImmortalWrt

- ✅ LVGL 由 framebuffer 输出改接 ImmortalWrt 的用户态 SPI 后端，使用官方固件提供的 `spidev`、GPIO 字符设备和 LED 背光接口。
- ✅ 根据板型和设备树识别 GC9307，启动时将 `spi3.0` 绑定到 `spidev`。
- ✅ 通过 `/dev/spidev3.0` 写入屏幕命令和 RGB565 像素，SPI 传输速率上限为 50 MHz。
- ✅ 使用 GPIO 控制命令与数据切换和面板复位，通过 LED 接口控制背光。

### 2. 使用原生 LuCI 配置界面

- ✅ 将上游 Lua CBI 界面改为原生 LuCI JavaScript 表单，入口为「服务 → XGP 屏幕」。
- ✅ 支持在 LuCI 中启用或停用屏幕、设置轮播和流量监控接口，以及手动清零流量统计。
- ✅ 通过 `rpcd` 管理访问权限。设置保存到 UCI，应用后由 procd 重载屏幕服务。

### 3. 配置帧率和切页效果

- ✅ 帧率上限可选 15、20、25 或 32 FPS，默认 32 FPS。实际帧率随切页效果和刷新面积变化。
- ✅ 各轮播页面可独立设置启用状态和停留时间，使用拖动手柄或 ↑、↓ 调整轮播顺序。
- ✅ 支持直接切换、淡入、滑动和覆盖等 10 种切页方式。转场动画时长为 300 ms。 [切页动画](#切页动画)

### 4. 按时段控制亮屏

- ✅ 背光亮度从 10% 到 100%，每 10% 一档，默认 100%。
- ✅ 「始终开启」为默认亮屏方式。
- ✅ 「固定时段」按路由器本地时间每天执行，支持跨午夜。
- ✅ 「日出开启、日落关闭」由设备根据所在地经纬度判断昼夜。
- ✅ 计划熄屏时关闭背光，暂停画面刷新和数据采集。 [配置详情](#配置文件)

### 5. 更新网络、调制解调器和温度信息

- ✅ 通过 netifd 获取 WAN IPv4 地址、实际拨号设备和 LAN 三层设备，显示 WAN、Modem 和 LAN 地址，统计 LAN 的 IPv4 ARP 条目。
- ✅ 支持按 `wwan*` 和 `rmnet_mhi*` 接口名前缀查找 Modem IP。
- ✅ 读取 `luci-app-fm350` 提供的频段、温度和信号等信息，通过只读 AT 命令查询电压与 AMBR。QModem 可提供调制解调器信息及其支持的 CQI 指标。
- ✅ 新增温度监控页，集中显示 CPU、GPU、Wi-Fi 网卡和 5G 模组温度，可在「页面轮播」中调整顺序和停留时间。

### 6. 构建 APK 和独立语言包

- ✅ 主包 `luci-app-xgp-v3-screen` 提供屏幕服务和英文 LuCI 界面。
- ✅ 简体中文翻译可按需安装，包名为 `luci-i18n-xgp-v3-screen-zh-cn`。
- ✅ 使用 ImmortalWrt `rockchip/armv8` SDK 构建 APK，用户态依赖由官方软件源提供。 [编译安装](#编译安装) · [依赖详情](#依赖)

## 项目结构

```
xgp-v3-screen/
├── Makefile                    # ImmortalWrt 用户态软件包
├── kmod-fb-tft-gc9307/         # 社区版驱动参考源码
├── files/
│   ├── bind-panel.sh          # 检查板型并绑定 spidev
│   ├── modem_info.py          # Modem 信息获取脚本
│   ├── network_devices.sh     # 查询 Modem 和 LAN 对应的网络设备
│   ├── xgp_screen.config      # 默认 UCI 配置
│   ├── uci-defaults-xgp-screen # UCI 初始化脚本
│   └── zz_xgp_screen.init     # procd 服务脚本
├── htdocs/                     # LuCI JavaScript 配置页
├── po/                         # LuCI 翻译
├── root/                       # LuCI 菜单、rpcd 权限及流量清零接口
└── src/
    ├── main.c                  # 主程序
    ├── gc9307_spi.c/h          # LVGL SPI 显示后端
    ├── screen_config.c/h       # 配置解析模块
    ├── screen_manager.c/h      # 屏幕管理器
    ├── temperature_page.c/h    # 温度采集和显示
    └── ui/                     # LVGL UI 文件
```

## 编译安装

### 前置条件

使用 ImmortalWrt `rockchip/armv8` SDK。安装前确认固件提供屏幕服务所需的设备接口。[依赖详情](#依赖)

### 1. 放置源码
```bash
# 将项目放入 OpenWrt 的 package 目录
cp -r xgp-v3-screen ~/openwrt/package/luci-app-xgp-v3-screen
```

### 2. 选择包
```bash
make menuconfig
# 进入 Utilities，选择 luci-app-xgp-v3-screen
# 如需简体中文，在 LuCI 中选择 luci-i18n-xgp-v3-screen-zh-cn
```

### 3. 编译
```bash
make package/luci-app-xgp-v3-screen/compile -j$(nproc)
```

主包的架构为 `aarch64_generic`。简体中文语言包的架构为 `noarch`，依赖主包。

GitHub Actions 在分支推送和拉取请求上运行回归测试。手动运行 **Build APK** 会在测试通过后使用 ImmortalWrt `rockchip/armv8` Snapshot SDK 构建主包和语言包。推送与 Makefile 版本一致的标签（例如 `v2.5-r2`）后，工作流会将两个 APK 和 `SHA256SUMS` 发布到 GitHub Release。

在安装了 C/C++ 编译器、Make、CMake、curl、Python 3 和 libjson-c 开发包的 Linux 主机上，可从仓库根目录运行以下命令。脚本将锁定版本的 LVGL 和 OpenWrt 库下载到指定的构建目录，校验 SHA256，然后编译并运行回归测试。

```sh
sh tests/run.sh /tmp/xgp-screen-tests
```

### 4. 安装
如果设备正在运行此前部署的 Lua 服务 `xgp-lcd`，先记录它的启用状态，然后停止并禁用它。确认旧进程已退出后再安装本包，安装时系统会尝试启动新服务。

```bash
/etc/init.d/xgp-lcd stop
/etc/init.d/xgp-lcd disable
apk add --allow-untrusted ./luci-app-xgp-v3-screen-2.5-r2.apk
```

如需简体中文 LuCI 配置页，再安装语言包，并将 LuCI 界面语言设为简体中文。

```bash
apk add --allow-untrusted ./luci-i18n-xgp-v3-screen-zh-cn-2.5-r2.apk
```

回退时，停止并禁用 `zz_xgp_screen`，确认其进程已退出，再按原启用状态启动 `xgp-lcd`。两个服务共用 `spidev` 绑定。

## 配置文件

在 LuCI 的「服务 → XGP 屏幕」中管理屏幕开关、页面轮播和流量统计。「保存」暂存配置，「保存并应用」提交配置并重载屏幕服务。单页停留时间填 `0` 时继承全局默认值。全局默认值必须大于 `0`，旧配置中的无效值按 5000 毫秒处理。

「帧率上限」可选 15、20、25 或 32 FPS，默认 32 FPS。实际帧率取决于切页效果和屏幕内容。

每页可单独设置启用状态、停留时间和顺序。通过 LuCI 停用屏幕时，屏幕服务和背光一并关闭，设置仍可编辑。保留服务的开机启动时，下次开机也会关闭背光。若旧服务 `xgp-lcd` 已启用或仍在运行，屏幕由旧服务控制。重新启用后按已保存的设置运行。

### 亮屏方式

- **始终开启**是默认模式。开启屏幕后持续亮屏。
- **固定时段**按路由器的本地时间每天亮屏。开启时间和关闭时间采用 24 小时制。关闭时间早于开启时间时，将于次日关闭。
- **日出开启、日落关闭**由设备根据所在地经纬度计算。填写带正负号的十进制度数。 [在 LatLong.net 查询经纬度](https://www.latlong.net/)

切换亮屏方式时，已保存的时段和经纬度会保留。

开机或应用设置时，屏幕服务按当前时间判断是否亮屏。计划熄屏期间暂停刷新和屏幕数据采集。

`skip_boot` 和 `skip_splash` 保留在 UCI 中供兼容。当前屏幕程序直接进入轮播。

配置文件位置: `/etc/config/xgp_screen`

```
config screen 'main'
    option enabled '1'
    option backlight_percent '100'
    option schedule_mode 'always'
    option max_fps '32'
    option scroll_type 'slide_up'
    option default_delay '5000'
    option skip_boot '0'
    option skip_splash '0'

config traffic 'settings'
    list interfaces 'eth1'
    list interfaces 'wwan0'
    list interfaces 'wwan0_1'
    option reset '0'

config page 'system_info'
    option enabled '1'
    option delay '5000'
    option order '1'

config page 'system_status'
    option enabled '1'
    option delay '5000'
    option order '2'

config page 'traffic'
    option enabled '1'
    option delay '5000'
    option order '6'

# ... 更多页面配置
```

### 切页动画

在 LuCI 中选择切换效果，或通过 UCI 的 `scroll_type` 设置。

| 配置值 | 效果 |
| --- | --- |
| `none` | 无动画 |
| `fade` | 淡入 |
| `slide_up` | 向上滑动（默认） |
| `slide_down` | 向下滑动 |
| `slide_left` | 向左滑动 |
| `slide_right` | 向右滑动 |
| `over_up` | 从下往上覆盖 |
| `over_down` | 从上往下覆盖 |
| `over_left` | 从右往左覆盖 |
| `over_right` | 从左往右覆盖 |

### 流量统计功能

统计页汇总所配置接口的上传和下载流量。接口列表支持按名称或前缀匹配，统计值根据大小在 B、KB、MB、GB 之间切换。

**支持的接口类型：**
- 有线WAN: `eth1`
- 移动网络: `wwan0`, `wwan0_1`, `wwan1` 等
- PPPoE拨号: `pppoe-wan`
- 通用WAN: `wan`, `wan6`

**配置示例：**
```bash
# 添加监控接口
uci add_list xgp_screen.settings.interfaces='eth1'
uci add_list xgp_screen.settings.interfaces='wwan'
uci commit xgp_screen

# 手动清零流量统计
uci set xgp_screen.settings.reset='1'
uci commit xgp_screen
/etc/init.d/zz_xgp_screen restart

# 屏幕下次显示流量统计页时清零，标志自动恢复为 0
```

**数据存储：**
- 亮屏且流量页首次打开后，每 2 秒按设备分别采样。首次观察某个设备时建立基线，从下一次采样起累计增量。同一接口匹配多个前缀时仅计一次。
- 使用路由器本地日期区分当日流量。跨午夜的采样区间计入采样结束日，包括计划熄屏后首次采到的增量。历史总量连续累计。
- 状态文件为 `/etc/xgp_screen_traffic.dat`，兼容原有的五字段文本格式。有变更时每 5 分钟保存一次，清零和正常退出时立即保存。异常断电可能丢失上次保存后的增量。
## 依赖

- **固件提供的设备接口**包括 `spidev`、GPIO 字符设备和板载背光接口。当前包的设备检查针对 `nlnet,xiguapi-v3` 及设备树中的 `galaxycore,gc9307`。
- **官方软件源提供的运行时依赖**包括执行 Modem 采集脚本的 `python3`、读取原生 UCI 配置的 `libuci`、`libpthread`、`libstdcpp` 和 LuCI 基础包 `luci-base`。
- **构建依赖**包括 ImmortalWrt `rockchip/armv8` SDK 和用于编译 LuCI 翻译的 `luci-base/host`。
- **可选调制解调器数据源**为 `luci-app-fm350` 或 QModem。设备安装了相应管理插件后，屏幕即可读取其提供的调制解调器信息。

## 服务管理

```bash
# 启动
/etc/init.d/zz_xgp_screen start

# 停止
/etc/init.d/zz_xgp_screen stop

# 重启
/etc/init.d/zz_xgp_screen restart

# 查看状态
ps | grep zz_xgp_screen
```

## 许可证

GPL-3.0-only

屏幕使用小米 MiSans 字体。16 和 24 像素字形沿用社区版提交 `85b792d` 的生成文件，上游未记录原始 TTF 的版本号。主包在 `/usr/share/doc/xgp-v3-screen/` 安装第三方声明、小米公开的 MiSans 许可协议、LVGL 的 MIT 许可及其内置组件的许可文本。[上游字体资源](https://github.com/junhong-l/xgp-v3-screen/tree/85b792d2dd224b8c45811ec260e580df51a499e7/src/ui/fonts) · [第三方声明](files/NOTICE) · [MiSans 字体许可协议](files/licenses/MiSans-license.pdf)

## 致谢

- 原始项目作者 [zzzz0317](https://github.com/zzzz0317)
  - [xgp-v3-screen](https://github.com/zzzz0317/xgp-v3-screen) - 屏幕控制程序
  - [kmod-fb-tft-gc9307](https://github.com/zzzz0317/kmod-fb-tft-gc9307) - GC9307 驱动
- [LVGL](https://lvgl.io/) - 嵌入式图形库
