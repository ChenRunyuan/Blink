# Blink 模块依赖与接口说明

本文档描述解耦重构后的模块边界、依赖关系、公开接口与移植方式。重构目标：

- 单一职责：硬件/协议模块只做自己的事，不负责调度、不负责日志输出。
- 依赖倒置：调度器由应用层使用；日志/业务策略由应用层实现；**硬件引脚与电平由外部配置注入，库内不含固定接线**。
- 可独立移植：任意单个模块库复制到其他工程，只需调用它的 `Init`（传入引脚等配置）+ `Tick` 即可运行。
- 当前行为：配网热点为开放热点（无密码），10 分钟无操作自动退出；密钥在 `secrets.h` 中配置（仓库内为 `****`，下载后替换）。
- 硬件与 App 映射统一在根目录 `device_config.h` 中配置，详见 [CONFIG.md](CONFIG.md)。

> 文档状态：最终版本（2026-12-01），与当前 `master` 代码一致。

---

## 1. 总体架构

项目目录（最终结构）：

```text
Blink/
├─ Blink.ino                 # Arduino 入口
├─ secrets.h                 # 点灯 Key（仓库内为 ****，下载后替换）
├─ device_config.h           # 硬件引脚/电平/按键阈值/App 控件映射（统一外部配置）
├─ src/                      # 应用层与组合根
├─ libs/                     # 11 个可复用库
├─ tools/                    # 构建与库同步脚本
├─ docs/                     # 架构与移植文档
├─ README.md
└─ .github/workflows/ci.yml  # CI：固件编译
```

分层关系：
```
                          +-----------------------------+
                          |  应用层（本工程，非库）      |
                          |  Blink.ino / src/init.cpp   |
                          |  app_led / app_key          |
                          |  app_wifi / app_cmd         |
                          |  blinker_app                |
                          +--------------+--------------+
                                         |
              +--------------------------+--------------------------+
              |                          |                          |
   +----------v----------+    +----------v----------+    +----------v----------+
   | 公共基础组件         |    | 被动功能模块         |    | 第三方库             |
   | BlinkLoopSched      |    | BlinkLed            |    | Blinker / WiFi      |
   | BlinkLog            |    | BlinkKey            |    | WebServer / DNS     |
   | BlinkConfig         |    | BlinkBuzzer         |    | Preferences         |
   | BlinkTimeFmt        |    | BlinkUart           |    |                     |
   +---------------------+    | BlinkCmd            |    |                     |
                              | BlinkWiFi           |    |                     |
                              | BlinkWiFiStore      |    |                     |
                              +---------------------+    +---------------------+
```

关键约定：

1. **功能模块不包含 `#include "loop_sched.h"`**，不自行注册任务。
2. **功能模块不包含业务日志**。需要日志时通过事件钩子/返回值把信息交给应用层。
3. **模块之间只通过公开头文件交互**，不访问彼此的内部静态变量。
4. 应用层是唯一的“组合根”（composition root）：统一完成初始化、任务注册、日志接线。
5. **硬件库不含任何具体引脚/电平定义**：`Led_Attach` / `Key_Attach` / `Buzzer_Attach` 的参数由 `device_config.h` 提供，改接线只需改配置。

---

## 2. 依赖关系

### 2.1 库级依赖

| 模块 | 依赖 | 说明 |
| --- | --- | --- |
| BlinkConfig | Arduino.h、标准库 | 纯公共基础头文件，不含逻辑 |
| BlinkLog | Arduino.h | 公共日志组件，仅应用层/需要日志的模块使用 |
| BlinkLoopSched | Arduino.h | 公共调度组件，仅应用层使用 |
| BlinkTimeFmt | Arduino.h、time.h | 网络状态通过 `TimeFmtNetworkReadyFn` 注入，无 WiFi 依赖 |
| BlinkLed | Arduino.h、math.h | **多实例、无调度器、无日志、无固定引脚**，引脚/点亮电平由 `Led_Attach` 传入 |
| BlinkKey | Arduino.h | **多实例、无调度器、无固定引脚**，引脚/电平/按键阈值由 `Key_Attach` 传入 |
| BlinkBuzzer | Arduino.h | **多实例、无调度器、无固定引脚**，引脚/极性/时长由 `Buzzer_Attach` 传入 |
| BlinkUart | Arduino.h、string.h | **多实例、无调度器、无 cmd 依赖**，串口对象与行处理函数由外部注入 |
| BlinkCmd | BlinkConfig | 只做文本解析/分发，无业务含义 |
| BlinkWiFiStore | BlinkConfig、BlinkLog | 存储格式与平台介质分离（`wifi_store_port`） |
| BlinkWiFi | BlinkConfig、BlinkLog、BlinkWiFiStore、WiFi、WebServer、DNSServer | 配网/连接/自愈，无调度器依赖 |

### 2.2 应用层依赖

| 应用文件 | 依赖的模块 | 职责 |
| --- | --- | --- |
| `Blink.ino` | BlinkLoopSched | `setup()` 清空调度表并调用 `userInit()`；`loop()` 调用 `loopSchedRun()` |
| `src/init.cpp` | 全部模块 + BlinkLoopSched + BlinkCmd | 唯一装配点：初始化硬件、注册所有任务、注入回调 |
| `src/app_led.cpp` | BlinkLed、BlinkWiFi、blinker_app、BlinkLog | 业务状态 → 灯效；LED 事件 → 日志 |
| `src/app_key.cpp` | BlinkKey、BlinkLed、BlinkBuzzer、blinker_app、BlinkWiFi | 按键事件 → 业务动作 |
| `src/app_wifi.cpp` | BlinkWiFi、BlinkBuzzer | WiFi 状态 → 提示音 |
| `src/app_cmd.cpp` | BlinkCmd、BlinkLed、BlinkBuzzer、BlinkWiFi、BlinkWiFiStore、blinker_app、BlinkTimeFmt | 注册串口调试命令 |
| `src/blinker_app.cpp` | BlinkWiFi、BlinkLed、BlinkBuzzer、BlinkLog、Blinker | 点灯云接入 |

---

## 3. 各模块公开接口

### 3.1 BlinkLed

职责：只负责“怎么亮”，不判断 WiFi/云端状态；**多实例句柄**，每路 LED 一个 `LedHandle`。

```c
void Led_Attach(LedHandle *led, uint8_t pin, uint8_t activeLevel); // 绑定引脚/点亮电平
void Led_Tick(LedHandle *led);              // 每轮 loop 调用，推进灯效
void Led_SetEventHook(LedHandle *led, LedEventHook hook); // 可选事件回调
bool Led_SetPattern(LedHandle *led, LedPattern_t pattern); // 切换灯效
void Led_ManualSet(LedHandle *led, bool on);  // 手动接管：常亮/常灭
bool Led_ManualToggle(LedHandle *led);        // 翻转并接管
void Led_ManualRelease(LedHandle *led);       // 释放接管
bool Led_IsManual(const LedHandle *led);      // 是否手动接管
bool Led_IsOn(const LedHandle *led);          // 手动接管时的逻辑开关状态
bool Led_IsBooting(const LedHandle *led);     // 是否仍在自检
```

事件类型：`LED_EVENT_BOOT_START / BOOT_DONE / MANUAL_ON / MANUAL_OFF`。

使用方式（多路 LED 时定义多个句柄即可）：

```cpp
static LedHandle s_led1;   // 第二路再加 s_led2 并 Attach 到另一个引脚

void setup() { Led_Attach(&s_led1, 2, HIGH); }   // 按实际接线填写引脚与点亮电平
void loop()  { Led_Tick(&s_led1); }
```

### 3.2 BlinkKey

职责：消抖与事件判定，不包含任何业务行为；**多实例句柄**，每个按键一个 `KeyHandle`。

```c
void Key_Attach(KeyHandle *key, uint8_t pin, uint8_t activeLevel, bool usePullup,
                uint16_t debounceMs, uint16_t longMs, uint16_t doubleMs);
void Key_Tick(KeyHandle *key);              // 每轮 loop 调用，扫描并分发事件
void Key_RegEvent(KeyHandle *key, uint8_t event, KeyEventHandler handler);
```

事件：`KEY_EVENT_PRESS / SHORT / LONG / DOUBLE`。多个按键各自注册回调，互不干扰。

### 3.3 BlinkBuzzer

职责：有源蜂鸣器“响 N 声”的非阻塞相位控制；**多实例句柄**，每个蜂鸣器一个 `BuzzerHandle`。

```c
void Buzzer_Attach(BuzzerHandle *bz, uint8_t pin, uint8_t onLevel, uint8_t offLevel,
                   uint16_t onMs, uint16_t offMs);
void Buzzer_Tick(BuzzerHandle *bz);                    // 每轮 loop 调用，推进响/静相位
void buzzer_beep(BuzzerHandle *bz, unsigned int freq, unsigned int times);
bool buzzer_is_busy(const BuzzerHandle *bz);
```

`Buzzer_Tick` 空闲时立即返回，因此可以常驻调度表。

### 3.4 BlinkUart

职责：串口逐行接收，不解析命令、不依赖 cmd；**多实例句柄**，每个串口一个 `UartHandle`。

```c
typedef void (*UartLineHandler)(const char *line);
typedef struct UartHandle { HardwareSerial *serial; ... } UartHandle;
void UART_Attach(UartHandle *uart, HardwareSerial *serial, uint32_t baudRate);
void UART_SetLineHandler(UartHandle *uart, UartLineHandler handler); // 例如注入 Cmd_Dispatch
void UART_Tick(UartHandle *uart);            // 每轮 loop 调用
```

### 3.5 BlinkCmd

职责：`<命令名>[,参数]` 的解析、注册表与分发；不依赖调度器和业务模块。

```c
bool Cmd_Register(const char *name, CmdHandler_t handler, const char *desc); // 表满/参数无效返回 false
void Cmd_Reset(void);
bool Cmd_Parse(const char *line, CmdLine_t *out);
void Cmd_Dispatch(const char *line);
bool Cmd_NameEq(const char *a, const char *b);
```

### 3.6 BlinkWiFi

职责：STA 自动连接、AP 强制门户配网、连接超时、失联自愈。

```c
void Wifi_Init(void);                       // 读取已保存网络，扫描后连接最强，或进入配网
void Wifi_Tick(void);                       // 每轮 loop 调用：看门狗 + 扫描选择 + 连接超时 + 配网网页/DNS
void Wifi_StartConfigMode(void);
bool wifi_is_connected(void);
bool Wifi_IsConnecting(void);
bool Wifi_IsConfigMode(void);
void Wifi_RegConnectHook(void (*fn)(void)); // STA 刚连上时通知应用层
const char *Wifi_GetSsid(void);             // 当前选中/连接的 SSID（无配置返回空串）
const char *Wifi_GetPassword(void);         // 当前选中/连接的密码
```

行为要点：

- 配网热点：`ESP_XXXXXX`，开放热点（无密码），10 分钟无操作自动重启
- 最多保存 5 组 WiFi；开机扫描已保存网络，优先连接信号最强的一组，失败时依次尝试其余网络
- 连接超时后按 5s→60s 指数退避重连；失联超过 10 分钟重启
- 配网页支持新增、列出与删除已保存 WiFi；保存接口仅接受 `POST /save`，SSID 做 JSON/HTML 转义

### 3.7 BlinkWiFiStore

职责：最多 5 组 SSID/密码持久化，平台差异由 `wifi_store_port` 适配；旧版单网络配置会自动转换。

```c
bool WifiStore_Add(const char *ssid, const char *pass);   // 新增或更新；已满且非更新时 false
bool WifiStore_Remove(const char *ssid);                  // 删除指定 SSID
uint8_t WifiStore_List(WifiStoreAp_t *out, uint8_t max);  // 枚举全部，返回数量
uint8_t WifiStore_Count(void);                            // 已保存数量
bool WifiStore_Clear(void);                               // 清空全部，失败返回 false
```

### 3.8 BlinkTimeFmt

职责：运行时长格式化；网络状态通过函数指针注入。

```c
typedef bool (*TimeFmtNetworkReadyFn)(void);
void TimeFmt_Init(TimeFmtNetworkReadyFn network_ready);
void TimeFmt_FormatUptime(unsigned long totalSec, char *out, size_t outLen);
```

### 3.9 公共基础组件

```c
// BlinkLoopSched
CbResult_t registerLoopCallBack(LoopFunc_t loopF);
CbResult_t unRegisterLoopCallBack(const char *funcName);
void mainInit(void);
void loopSchedRun(void);

// 可选项：
//   LOOP_SCHED_IDLE_MS  每轮空闲休眠毫秒数（默认 1）
//   LOOP_SCHED_PROFILE  置 1 时记录每个任务的最大耗时
#if LOOP_SCHED_PROFILE
void loopSchedDumpProfile(Print &out);
#endif

// BlinkLog：日志带 [millis] 时间戳
size_t Log_Printf(const char *fmt, ...);
// 宏：LOG_I / LOG_W / LOG_E / LOG_BARE
```

---

### 3.10 应用层云降级（src/blinker_app.cpp）

职责：在点灯云连续连接失败时保障本地功能可用。

- 每 5 秒（与 Blinker 内部重连间隔一致）记一次失败；连续 5 次后断开云端，切换本地独立模式。
- 本地模式下不调用 `Blinker.run()`，LED/按键/蜂鸣器/串口命令照常运行。
- 每 5 分钟发起一次云端重连；ESP32 使用一次性后台任务执行连接，不阻塞本地业务。
- 重连成功立即恢复云端协同，并补发当前 LED 状态；失败则继续保持本地模式。
- 关键日志：失败计数、模式切换、重连尝试与结果。

---

## 4. 本次解耦改动清单

### 4.1 移除的“自注册”接口

| 旧接口 | 新接口 | 说明 |
| --- | --- | --- |
| `Led_StatusLoop()` | `Led_Tick()` | 由应用层注册 |
| `BreathingLampLoop()` | `Led_Tick()` | 兼容别名移除 |
| `unRegisterBreathingLamp()` | 无 | 调度器概念不应出现在驱动中 |
| `Key_Loop()` / `unRegisterKey()` | `Key_Tick()` | 由应用层注册 |
| `Buzzer_Loop()` / `unRegisterBuzzer()` | `Buzzer_Tick()` | 常驻 Tick，空闲立即返回 |
| `UART_Task()` | `UART_Tick()` | 由应用层注册 |
| `Wifi_Loop()` / `unRegisterWifi()` | `Wifi_Tick()` | 连接/配网/看门狗统一推进 |

### 4.2 断开的直接依赖

| 原有耦合 | 处理方式 |
| --- | --- |
| `led.cpp → loop_sched.h` | 删除；改为 `Led_Tick()` |
| `led.cpp → Log.h`（3 条日志） | 删除；改为 `Led_SetEventHook()`，由 `app_led.cpp` 输出同样文案 |
| `key.cpp → loop_sched.h` | 删除；改为 `Key_Tick()` |
| `buzzer.cpp → loop_sched.h` | 删除；改为 `Buzzer_Tick()` |
| `uart.cpp → loop_sched.h` | 删除；改为 `UART_Tick()` |
| `uart.cpp → cmd.h` | 删除；改为 `UART_SetLineHandler()` 注入 `Cmd_Dispatch` |
| `wifi.cpp → loop_sched.h` | 删除；改为 `Wifi_Tick()` |

### 4.3 应用层接线（src/init.cpp）

`userInit()` 中的装配顺序：

```text
UART_Attach(&s_debugUart, &Serial, DEV_UART_BAUD) + UART_SetLineHandler(&s_debugUart, Cmd_Dispatch) + register(debugUartTick)
AppLed_AttachEvents(&s_statusLed)          // 先装日志钩子并绑定状态灯实例
Led_Attach(&s_statusLed, DEV_LED_PIN, DEV_LED_ACTIVE_LEVEL) + register(statusLedTick)
Key_Attach(&s_bootKey, DEV_KEY_PIN, ...) + register(bootKeyTick)
Buzzer_Attach(&s_buzzer, DEV_BUZZER_PIN, ...) + register(buzzerTick)
register(AppLed_Task) / AppKey_Init(&s_bootKey, &s_statusLed, &s_buzzer)
AppWifiPolicy_Init(&s_buzzer) + register(AppWifi_Task)
Wifi_Init() + register(Wifi_Tick)
BlinkerApp_Init(&s_statusLed, &s_buzzer) + register(BlinkerApp_Task)
TimeFmt_Init(wifi_is_connected)
AppCmd_Init(&s_statusLed, &s_buzzer)
```

`DEV_*` 全部来自根目录 `device_config.h`；实例句柄定义在 `init.cpp`，`Tick` 通过
`statusLedTick()` / `bootKeyTick()` / `buzzerTick()` 这类无参包装函数注册进调度器。
`AppLed_AttachEvents(&s_statusLed)` 必须在 `Led_Attach(...)` 之前调用，否则收不到“上电自检开始”事件。
各配置项含义与取值范围见 [CONFIG.md](CONFIG.md)。

---

## 5. 单模块移植指南

以 BlinkLed 为例：

1. 复制仓库根目录的 `libs/BlinkLed` 到目标工程的 libraries 目录。
2. 目标工程中：

```cpp
#include <led.h>

static LedHandle s_led;               // 同一工程可定义多个句柄

void setup() { Led_Attach(&s_led, 2, HIGH); }   // 引脚与点亮电平由使用方传入
void loop()  { Led_Tick(&s_led); }
```

3. 如需业务灯效，调用 `Led_SetPattern(&s_led, ...)`；如需日志，注册 `Led_SetEventHook(&s_led, ...)`。
4. 不需要 BlinkLoopSched、BlinkLog 或任何其他 Blink 库。

其他模块同理：

- BlinkKey：`Key_Attach(&key, pin, activeLevel, usePullup, debounceMs, longMs, doubleMs)` + `Key_Tick(&key)`，可选 `Key_RegEvent(&key, ...)`。
- BlinkBuzzer：`Buzzer_Attach(&bz, pin, onLevel, offLevel, onMs, offMs)` + `Buzzer_Tick(&bz)`，调用 `buzzer_beep(&bz, ...)`。
- BlinkUart：`UART_Attach(&uart, &Serial, baud)` + `UART_SetLineHandler(&uart, ...)` + `UART_Tick(&uart)`，可绑定 Serial1/Serial2。
- BlinkCmd：直接 `Cmd_Register()` / `Cmd_Dispatch()`。
- BlinkWiFi：`Wifi_Init()` + `Wifi_Tick()`；需要持久化时同时携带 BlinkWiFiStore（及其依赖 BlinkConfig、BlinkLog）。
- BlinkTimeFmt：`TimeFmt_Init(cb)` + `TimeFmt_FormatUptime()`。

---

## 6. 编译与验证结果

验证环境：`esp32:esp32:esp32da`（ESP32-WROOM-DA Module）+ ESP32 Arduino core **2.0.9**，arduino-cli。

| 验证项 | 结果 |
| --- | --- |
| 11 个库联合编译链接 | 通过（BlinkConfig/Log/LoopSched/Led/Key/Buzzer/Uart/Cmd/TimeFmt/WiFiStore/WiFi） |
| 全部库示例 | 通过（LedDemo / KeyDemo / BuzzerDemo 已按新接口改为外部传入引脚后重新编译） |
| 实际 Blink 固件（含 Blinker 0.3.10230510，core 2.0.9，默认分区） | 通过：Flash 1,156,101 B（88%），RAM 55,556 B（16%） |
| GitHub Actions 固件编译 | 已接入，Push/PR 自动执行 |

### 关于 ESP32 core 版本（重要）

本项目原始可正常连云端的编译环境是 **ESP32 Arduino core 2.0.9**（开发板 `ESP32-WROOM-DA Module`，默认分区）。中途环境升级到 core 4.0.0 后出现两个问题：

1. Blinker 0.3.10230510 引用了 core 4.0.0 已删除的旧头文件，无法编译；
2. 即使补丁后能编译，Blinker 0.3.x 在 core 4.0.0 上的运行时行为也不稳定，可能出现 WiFi 反复重连、云端连接不上。

因此推荐继续使用 **core 2.0.9**。已重新安装该版本，上述完整工程编译通过（1,148,809 B / 54,956 B）。

### Blinker 兼容补丁（按核心版本自动生效）

为兼顾 core 2.0.9 与 core 4.0.0，本地 Blinker 库做了条件编译补丁：

- `Blinker/src/Functions/BlinkerUpdater.cpp`
  - ESP-IDF 5.x（core 3.x/4.x）：用 `esp_partition.h` + `esp_flash.h` 并补充 `SPI_FLASH_SEC_SIZE`；
  - 旧核心：保持原来的 `esp_spi_flash.h`。
- `Blinker/src/modules/WebSockets/WebSockets.cpp`
  - ESP-IDF 5.x：用 `hal/sha_types.h` + `sha/sha_core.h`；
  - ESP-IDF 4.x（core 2.x）：保持原来的 `esp32/sha.h`。

注意：重新安装或升级 Blinker 会覆盖以上补丁。

如果以后确实要使用 core 4.0.0，还需要把分区方案改为 Huge APP（默认 1.2MB 分区放不下 1.4MB 固件），但 Blinker 的运行时兼容性仍需自行验证：

```text
工具 -> Partition Scheme -> Huge APP (3MB No OTA/1MB SPIFFS)
```

以上补丁只改本地第三方库，不涉及本项目的模块解耦代码。

---

## 7. 版本依赖风险清单

**已验证可用的版本组合（请以此为准）：**

| 组件 | 版本 |
| --- | --- |
| ESP32 Arduino core | 2.0.9 |
| 开发板 | ESP32-WROOM-DA Module（`esp32:esp32:esp32da`） |
| 分区方案 | Default 4MB with spiffs（1.2MB APP） |
| Blinker | 0.3.10230510 |
| Arduino CLI | Arduino IDE 2 内置版本 / 独立 arduino-cli |

### 7.1 风险分级

| 风险 | 等级 | 说明与处理 |
| --- | --- | --- |
| Blinker 0.3.x 运行时不兼容 core 3.x/4.x | **高** | 已实际导致 WiFi 反复重连、云端连不上。固定 core 2.0.9，不要自动升级。 |
| Blinker 兼容补丁被覆盖 | **高（运维）** | 重装/升级 Blinker 会丢失 `BlinkerUpdater.cpp`、`WebSockets.cpp` 的条件补丁。升级后需重新检查。 |
| `analogWrite()` 的 LEDC 默认参数变化 | 中 | core 2.x/3.x/4.x 的 PWM 频率/分辨率默认值不同，LED 亮度或闪烁节奏可能变化。升级核心后需实测 LED 自检、呼吸灯。 |
| WiFi 自动重连/省电策略变化 | 中 | 不同核心的 `WiFi.setAutoReconnect`、modem sleep 行为可能不同，可能影响掉线恢复和 MQTT 稳定性。升级后需做断网重连测试。 |
| Arduino 库不锁定版本 | 中 | 通过 `tools/build.ps1` 校验 core 2.0.9、`tools/sync_libs.ps1` 校验库哈希，CI 复用同一组合；重装环境仍以本文档版本表为准。 |
| 配网热点为开放热点 | 中（按需求） | 未配网或长按进入配网时开启，附近设备可直接访问 `192.168.4.1`；已有 10 分钟无操作自动退出。部署环境需知晓该行为。 |
| 点灯密钥固定 | 低 | 密钥在 `secrets.h` 中配置；仓库只提交 `****`，本地替换后请勿提交；如需更换需重新编译固件。 |
| `WiFi.persistent()`、`WebServer::send_P()` 等旧 API | 低 | 在 core 4.0.0 上仍可编译，但未来可能废弃；升级时关注编译警告。 |
| `configTime()` / SNTP、`Preferences` | 低 | 公共 Arduino API，2.x/3.x/4.x 基本稳定。 |
| 私有 ESP-IDF 头文件 | 无 | 本项目代码只使用 Arduino 公共 API，没有直接 include `esp_*`/`soc/`/`hal/` 私有头。 |

### 7.2 升级任何版本前的回归清单

1. 编译通过，且 Flash/RAM 未超限。
2. WiFi 能读取已保存配置并连接；长按按键能进入开放热点配网，且 10 分钟无操作后自动退出。
3. LED 上电自检、各状态灯效正常。
4. 点灯 App 能连上云端，按键事件和 LED 开关能同步。
5. 串口命令 `status` / `wifi` / `wifiscan` / `wifiset` 正常。
6. 断网 10 分钟后看门狗能自动恢复。

> 结论：当前代码除 Blinker 外没有发现新的硬性版本绑定；主要风险集中在 Blinker 0.3.x 与 ESP32 core 版本。保持 core 2.0.9 是当前最稳妥的方案。



