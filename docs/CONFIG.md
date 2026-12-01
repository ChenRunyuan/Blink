# Blink 硬件与 App 映射配置说明

本文档说明本工程所有硬件相关配置项的位置、取值、修改方法与验证步骤。

## 1. 配置文件与原则

- 唯一配置文件：仓库根目录 **`device_config.h`**。
- `secrets.h` 只保存点灯 Secret Key（属于本地私密信息），不存放硬件配置，避免本地替换密钥时
  误删/误提交硬件参数，因此硬件配置单独成文件。
- `libs/` 下的驱动库（BlinkLed / BlinkKey / BlinkBuzzer 等）**不再包含任何具体引脚或电平定义**，
  只提供 `Init` + `Tick` 接口。`src/init.cpp` 在启动时把 `device_config.h` 中的值传入。
- 因此：改接线、改极性、改按键阈值、改 App 控件名，只需要修改 `device_config.h`，
  不需要改动 `libs/` 下任何库代码。

修改流程：

1. 打开根目录 `device_config.h`；
2. 修改对应宏的数值；
3. 重新编译并上传（`powershell -ExecutionPolicy Bypass -File tools\build.ps1`，或用 Arduino IDE 上传）；
4. 按第 4 节清单逐项验证。

> 不需要重新执行 `tools\sync_libs.ps1`：该脚本只同步 `libs/`，而配置文件在工程根目录，
> 会随工程一起编译。

## 2. 配置项总表

### 2.1 LED

| 配置项 | 默认值 | 取值范围 | 说明 |
| --- | --- | --- | --- |
| `DEV_LED_PIN` | `2` | 可用 GPIO 编号 | LED 信号脚；板载 LED 通常为 GPIO2 |
| `DEV_LED_ACTIVE_LEVEL` | `HIGH` | `HIGH` / `LOW` | 点亮电平；LED 另一端接 GND 用 `HIGH`，接 VCC（共阳/灌电流）用 `LOW` |

修改示例（LED 改到 GPIO4，且为低电平点亮）：

```cpp
#define DEV_LED_PIN                 4
#define DEV_LED_ACTIVE_LEVEL        LOW
```

### 2.2 按键

| 配置项 | 默认值 | 取值范围 | 说明 |
| --- | --- | --- | --- |
| `DEV_KEY_PIN` | `0` | 可用 GPIO 编号 | 按键信号脚；BOOT 键一般为 GPIO0 |
| `DEV_KEY_ACTIVE_LEVEL` | `LOW` | `LOW` / `HIGH` | 按下时的电平；按键另一端接 GND 用 `LOW`，接 VCC 用 `HIGH` |
| `DEV_KEY_USE_PULLUP` | `1` | `0` / `1` | `1`=启用芯片内部上拉（`INPUT_PULLUP`）；外部已有上下拉时填 `0` |
| `DEV_KEY_DEBOUNCE_MS` | `20` | 10 ~ 50 | 消抖稳定时间（毫秒），越小越灵敏但越易抖动 |
| `DEV_KEY_LONG_MS` | `1500` | 1000 ~ 3000 | 长按阈值（毫秒），按住达到该时长触发一次长按 |
| `DEV_KEY_DOUBLE_MS` | `400` | 200 ~ 600 | 双击窗口（毫秒），两下间隔小于该值判定为双击 |

修改示例（按键改到 GPIO5、按下接 VCC、使用外部下拉、长按 2 秒）：

```cpp
#define DEV_KEY_PIN                 5
#define DEV_KEY_ACTIVE_LEVEL        HIGH
#define DEV_KEY_USE_PULLUP          0
#define DEV_KEY_LONG_MS             2000
```

> 当 `DEV_KEY_ACTIVE_LEVEL` 为 `HIGH` 时，`DEV_KEY_USE_PULLUP` 一般应设为 `0`，
> 并在外部加下拉电阻，否则内部上拉会与按键电平冲突。

### 2.3 蜂鸣器

| 配置项 | 默认值 | 取值范围 | 说明 |
| --- | --- | --- | --- |
| `DEV_BUZZER_PIN` | `19` | 可用 GPIO 编号 | 蜂鸣器信号脚 |
| `DEV_BUZZER_ON_LEVEL` | `LOW` | `LOW` / `HIGH` | “响”的电平；低电平触发模块用 `LOW`，高电平触发用 `HIGH` |
| `DEV_BUZZER_OFF_LEVEL` | `HIGH` | `LOW` / `HIGH` | 静音电平，通常与 `DEV_BUZZER_ON_LEVEL` 相反 |
| `DEV_BUZZER_ON_MS` | `100` | 50 ~ 500 | 每声“响”的持续时长（毫秒） |
| `DEV_BUZZER_OFF_MS` | `100` | 50 ~ 500 | 两声之间的静音间隔（毫秒） |

排障：接上后“一直响”或“不响”，通常是触发电平反了，把 `DEV_BUZZER_ON_LEVEL` /
`DEV_BUZZER_OFF_LEVEL` 对调即可。注意 `ON` 与 `OFF` 必须为相反电平。

修改示例（蜂鸣器改到 GPIO23、高电平触发、每声响 200ms、间隔 100ms）：

```cpp
#define DEV_BUZZER_PIN              23
#define DEV_BUZZER_ON_LEVEL         HIGH
#define DEV_BUZZER_OFF_LEVEL        LOW
#define DEV_BUZZER_ON_MS            200
#define DEV_BUZZER_OFF_MS           100
```

### 2.4 串口

| 配置项 | 默认值 | 取值范围 | 说明 |
| --- | --- | --- | --- |
| `DEV_UART_BAUD` | `115200` | 9600 / 57600 / 115200 等 | 调试串口波特率；修改后串口工具需同步调整 |

### 2.5 点灯 App 组件映射

| 配置项 | 默认值 | 取值范围 | 说明 |
| --- | --- | --- | --- |
| `DEV_APP_LED_WIDGET` | `"btn-led"` | 点灯 App 中合法的数据键名 | LED 开关组件的数据键名 |
| `DEV_APP_BUZZER_WIDGET` | `"btn-buzzer"` | 点灯 App 中合法的数据键名 | 蜂鸣器按钮组件的数据键名 |

规则：**两边的字符串必须完全一致**（含大小写与短横线）。例如点灯 App 里把按键组件的数据键名
改成 `led-switch`，则配置改为：

```cpp
#define DEV_APP_LED_WIDGET          "led-switch"
```

修改后重新编译上传，App 上的按钮即可继续控制对应功能；无需改动 `src/blinker_app.cpp`。

## 3. 配置边界说明

以下内容属于“应用行为”，不在 `device_config.h` 中，修改时需改应用层代码：

| 需求 | 位置 |
| --- | --- |
| 短按/长按/双击分别做什么（开关灯、配网、上报） | `src/app_key.cpp` 的 `AppKey_Init()` |
| 灯效与 WiFi/云端状态的对应关系 | `src/app_led.cpp` |
| WiFi 提示音（连上响 3 声、未连接每 3 秒提示） | `src/app_wifi.cpp` |
| 串口命令集合 | `src/app_cmd.cpp` |

修改现有 LED/按键/蜂鸣器的引脚、极性、阈值、App 键名，只需改 `device_config.h`。

### 3.1 新增第二路 LED / 按键（多实例）

BlinkLed、BlinkKey、BlinkBuzzer 均已改为多实例句柄 API，新增同类硬件**不需要修改 `libs/`**，
在配置文件中加引脚、在 `src/init.cpp` 中加实例与 Tick 即可：

```cpp
/* device_config.h：新增第二路配置 */
#define DEV_LED2_PIN                4
#define DEV_KEY2_PIN                5
#define DEV_BUZZER2_PIN             23

/* src/init.cpp：新增实例、Tick 包装与业务回调 */
static LedHandle s_led2;
static KeyHandle s_key2;
static BuzzerHandle s_buzzer2;

static void led2Tick(void)    { Led_Tick(&s_led2); }
static void key2Tick(void)    { Key_Tick(&s_key2); }
static void buzzer2Tick(void) { Buzzer_Tick(&s_buzzer2); }
static void onKey2Short(void) { Led_ManualToggle(&s_led2); }  // 自定义：短按开关第二路 LED

void userInit(void)
{
    // ... 原有初始化 ...

    Led_Attach(&s_led2, DEV_LED2_PIN, HIGH);
    registerTask("led2Task", led2Tick);

    Key_Attach(&s_key2, DEV_KEY2_PIN, LOW, true, 20, 1500, 400);
    Key_RegEvent(&s_key2, KEY_EVENT_SHORT, onKey2Short);
    registerTask("key2Task", key2Tick);

    Buzzer_Attach(&s_buzzer2, DEV_BUZZER2_PIN, LOW, HIGH, 100, 100);
    registerTask("buzzer2Task", buzzer2Tick);
}
```

说明：

- 每个实例的状态、阈值、回调完全独立，互不影响。
- 串口同样支持多实例：`UART_Attach(&uart2, &Serial1, 115200)` + `UART_Tick(&uart2)`，可分别接不同串口设备。
- 第二路 LED 如需由点灯 App 控制，还需要在点灯 App 中新增组件，并在 `blinker_app.cpp` 中注册对应回调（属于新增功能）。
- 新增继电器等非 LED 输出，同样按“句柄 + Tick + 业务回调”的方式扩展。

## 4. 修改后验证清单

1. 编译无报错：`powershell -ExecutionPolicy Bypass -File tools\build.ps1`。
2. 上电后 LED 执行自检（3 短闪 + 1 长闪），说明 LED 引脚与极性正确。
3. 串口 115200 输出正常（若改了波特率，用新波特率连接）。
4. 按键：按下蜂鸣器响 1 声；短按翻转 LED；长按进入配网；双击在 App 收到事件。
5. 蜂鸣器：WiFi 连上响 3 声；未连接时每 3 秒响 1 声；串口 `buzzer 3` 响 3 声。
6. 点灯 App：LED 开关、蜂鸣器按钮、按键事件通知均正常。

## 5. 常见注意事项

- 避免使用启动/复用功能引脚：GPIO6~11（Flash）、GPIO34~39（仅输入）、GPIO1/3（串口 0）、
  GPIO0/2/12/15 等启动相关引脚需谨慎；本工程默认使用 GPIO2（LED）、GPIO0（BOOT 按键）、GPIO19（蜂鸣器）。
- `DEV_KEY_ACTIVE_LEVEL` 与外部上下拉方式必须匹配，否则会出现“一直按下”或“完全无反应”。
- 修改 App 键名后必须同步修改点灯 App 对应组件的数据键名，否则 App 控制无响应。
- 配置项均为编译期宏，修改后需要重新编译上传才能生效。
