# Blink

ESP32 点灯（Blinker）示例工程：WiFi 配网、LED 状态指示、按键交互、有源蜂鸣器、串口调试命令与点灯云接入。

工程按“驱动库 / 主循环调度 / 应用策略 / 组合根”分层，所有任务由 `src/init.cpp` 统一装配，模块之间不互相注册任务。

## 功能特性

- **WiFi 配网**：首次上电自动进入 AP 配网；最多保存 5 组 WiFi，开机扫描并自动连接信号最强的一组，失败时依次尝试其余网络
- **断线自愈**：连接失败按 5s→60s 退避重连；失联超过 10 分钟自动重启
- **LED 状态机**：上电自检、配网、连接中、连接失败、云端在线、手动开关
- **按键交互**：按下提示音、短按开关灯、长按重新配网、双击上报点灯 App
- **串口命令**：状态查看、LED/蜂鸣器控制、WiFi 扫描与串口配网、重启
- **点灯云**：WiFi 连上后自动接入，支持 App 开关灯与按键事件通知；连续 5 次连接失败自动降级本地模式，每 5 分钟后台静默重连，成功后无缝恢复
- **持续集成**：GitHub Actions 自动编译固件，防止版本漂移

## 目录结构

```text
Blink/
├─ Blink.ino                 # Arduino 入口（setup/loop）
├─ secrets.h                 # 点灯 Key（下载后把 **** 换成真实 Key）
├─ device_config.h           # 硬件引脚/电平/按键阈值/App 控件映射（统一外部配置）
├─ src/                      # 应用层与组合根
│  ├─ init.cpp / init.h      # 唯一装配点：初始化模块并登记所有任务
│  ├─ blinker_app.cpp/.h     # 点灯云接入
│  ├─ app_led.cpp/.h         # LED 状态决策
│  ├─ app_key.cpp/.h         # 按键业务
│  ├─ app_wifi.cpp/.h        # WiFi 提示音策略
│  └─ app_cmd.cpp/.h         # 串口命令实现
├─ libs/                     # 可复用本地库（LED/按键/蜂鸣器/UART/命令/日志/调度/WiFi/存储/时间）
├─ tools/                    # 构建与库同步脚本
├─ docs/MODULES.md           # 架构、模块接口、移植与版本风险说明
├─ docs/CONFIG.md            # 硬件与 App 映射配置说明
└─ .github/workflows/ci.yml  # GitHub Actions：固件编译
```

## 硬件

所有硬件引脚、电平与 App 控件映射统一在根目录 [device_config.h](device_config.h) 中配置，
`libs/` 下的驱动库不含任何固定引脚定义。

| 外设 | 默认 GPIO | 配置项（device_config.h） | 说明 |
| --- | --- | --- | --- |
| LED | `2` | `DEV_LED_PIN` / `DEV_LED_ACTIVE_LEVEL` | 板载或外接 LED；默认高电平点亮 |
| 有源蜂鸣器 | `19` | `DEV_BUZZER_PIN` / `DEV_BUZZER_ON_LEVEL` / `DEV_BUZZER_OFF_LEVEL` | 单 GPIO 驱动，默认低电平触发 |
| 按键 | `0` | `DEV_KEY_PIN` / `DEV_KEY_ACTIVE_LEVEL` / `DEV_KEY_USE_PULLUP` | BOOT 按键，默认低电平有效、内部上拉 |

按键阈值（`DEV_KEY_DEBOUNCE_MS` / `DEV_KEY_LONG_MS` / `DEV_KEY_DOUBLE_MS`）、
蜂鸣器每声时长（`DEV_BUZZER_ON_MS` / `DEV_BUZZER_OFF_MS`）、串口波特率（`DEV_UART_BAUD`）、
点灯 App 组件键名（`DEV_APP_LED_WIDGET` / `DEV_APP_BUZZER_WIDGET`）同样在该文件中配置。
完整取值说明与修改示例见 [docs/CONFIG.md](docs/CONFIG.md)。

开发板目标：`esp32:esp32:esp32da`（ESP32 系列均可，按实际板型调整 FQBN）。

## 快速开始

### 1. 环境要求

- Arduino IDE 2.x，或 `arduino-cli`
- **ESP32 core 2.0.9**（Blinker 0.3.x 在 core 3.x/4.x 上存在兼容风险）
- **Blinker 0.3.10230510**

```powershell
arduino-cli core install esp32:esp32@2.0.9
arduino-cli lib install "Blinker@0.3.10230510"
```

### 2. 配置密钥与硬件

打开根目录的 `secrets.h`，把 `****` 替换为点灯控制台分配的真实设备 Key 即可：

```cpp
#define BLINKER_AUTH_KEY "你的点灯 Secret Key"
```

修改后可直接编译；真实密钥不要提交，提交前请把该文件改回 `****`。

硬件接线与点灯 App 控件映射统一在根目录 `device_config.h` 中修改（LED/按键/蜂鸣器引脚与电平、
按键阈值、蜂鸣器时长、串口波特率、App 数据键名），无需改动 `libs/` 下任何代码。
逐项说明见 [docs/CONFIG.md](docs/CONFIG.md)。

### 3. 同步本地库并编译

```powershell
# 把 libs/ 同步到 Arduino 全局库目录，并用 SHA-256 校验
powershell -ExecutionPolicy Bypass -File tools\sync_libs.ps1

# 一键编译（同时校验 ESP32 core 版本）
powershell -ExecutionPolicy Bypass -File tools\build.ps1
```

也可以直接用 Arduino IDE 打开 `Blink.ino` 编译上传（需先执行一次 `sync_libs.ps1`，确保全局库与 `libs/` 一致）。

启用逐任务耗时统计（`status` 命令会输出每个任务的最大耗时）：

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Profile
```

## 首次配网

1. 设备未保存 WiFi 时自动进入 AP 模式，串口 115200 会打印热点名：
   - 热点：`ESP_XXXXXX`（开放热点，无密码）
2. 手机连接该热点，浏览器打开 `http://192.168.4.1`
3. 扫描 WiFi → 选择 SSID → 输入密码 → 保存（最多保存 5 组，可在“已保存的 WiFi”中删除）
4. 保存成功后设备自动重启，扫描已保存网络并连接信号最强的一组；失败会留在页面提示，不会假报成功
5. 配网模式 10 分钟无操作会自动重启回正常流程

> 长按按键可随时重新进入配网模式；`wifi clear` 清除全部配置后需重启生效。

## 状态指示

| 灯效 | 含义 |
| --- | --- |
| 3 短闪 + 1 长闪 | 上电自检 |
| 双短闪 | 配网模式 |
| 1Hz 慢闪 | WiFi 连接中 |
| 4 短闪 | WiFi 连接失败 |
| 2Hz 快闪 | WiFi 已连接，云端未连接 |
| 呼吸灯 | WiFi + 云端正常 |
| 常亮 / 常灭 | 手动接管（按键或 App 控制） |

## 按键

| 操作 | 行为 |
| --- | --- |
| 按下 | 蜂鸣器响 1 声 |
| 短按 | 翻转 LED（手动接管），同步点灯 App 开关 |
| 长按 | 上报“长按”，进入 WiFi 配网 |
| 双击 | 上报“双击”到点灯 App |

## 串口命令

串口参数：默认 `115200 8N1`（波特率可在 `device_config.h` 的 `DEV_UART_BAUD` 修改），命令以换行结束。

| 命令 | 说明 |
| --- | --- |
| `status` | WiFi/云端/LED/内存/运行时间 |
| `led on\|off\|toggle` | 控制 LED |
| `buzzer [1-5]` | 蜂鸣器响 N 声（默认 1） |
| `wifi status\|list\|config\|clear` | 查看状态 / 列出已保存 WiFi / 进入配网 / 清除全部配置 |
| `wifiscan` | 扫描附近 WiFi（两段式，避免阻塞） |
| `wifiset,SSID,密码` | 串口新增或更新 WiFi，例如 `wifiset,MyWiFi,12345678` |
| `wifidel,SSID` | 删除一组已保存的 WiFi |
| `blinker` | 查看点灯云连接状态（含本地独立模式） |
| `reboot` | 重启设备 |

## 构建与验证

```powershell
# 同步本地库（SHA-256 校验）
powershell -ExecutionPolicy Bypass -File tools\sync_libs.ps1

# 一键编译（同时校验 ESP32 core 版本）
powershell -ExecutionPolicy Bypass -File tools\build.ps1
```

推送到 GitHub 后，`.github/workflows/ci.yml` 会自动安装 ESP32 core 2.0.9 与 Blinker，使用仓库中的 `****` 模板编译固件，确保仓库代码始终可构建。

## 架构说明

详细模块接口、依赖方向、移植步骤与版本风险见 [docs/MODULES.md](docs/MODULES.md)；
硬件与 App 映射配置见 [docs/CONFIG.md](docs/CONFIG.md)。

核心约定：

- 硬件库只提供 `Attach`/`Init` + `Tick`，不注册任务、不打印业务日志、**不含固定引脚**
- LED/按键/蜂鸣器/串口库支持多实例（`LedHandle` / `KeyHandle` / `BuzzerHandle` / `UartHandle`），新增第二路只需在 `init.cpp` 增加实例与 Tick
- 引脚/电平/阈值/App 控件名全部在根目录 `device_config.h` 配置，改接线不需要改库
- 应用策略只做决策，任务统一在 `src/init.cpp` 登记
- 任务必须短小非阻塞，定时逻辑使用 `millis()`
- 主循环每轮空闲休眠 1ms，避免全速空转

## 安全注意事项

- 仓库中的 `secrets.h` 只保留 `****` 占位；本地替换为真实 Key 后请勿提交
- 提交前请确认 `git diff secrets.h` 中没有真实密钥
- 配网热点为开放热点（无密码）；仅在未配网或长按进入时开启，10 分钟无操作自动退出
- 最多保存 5 组 WiFi；开机选择信号最强的一组，连接失败会自动尝试下一组
- 配网页面保存接口仅接受 POST，并对 SSID 做转义
- 设备密钥固定在 `secrets.h` 中配置，请勿外传

## 常见问题

| 现象 | 排查 |
| --- | --- |
| 编译提示找不到本地库 | 先运行 `tools\sync_libs.ps1`，并确认 `BlinkLibs` 联接/`libs/` 未被移动 |
| 编译报 Blinker 相关错误 | 确认 ESP32 core 为 **2.0.9**、Blinker 为 **0.3.10230510** |
| 配网页扫描列表空白 | 强制刷新页面；确认设备已刷入最新固件 |
| 保存 WiFi 后仍进配网 | 串口查看保存失败原因；检查 SSID/密码长度 |
| Flash 占用接近上限 | 当前约 87%；新增功能前先评估分区与裁剪 |

## 版本

- ESP32 Arduino core：`2.0.9`
- Blinker：`0.3.10230510`
- 固件版本：以 Git 提交号标识
