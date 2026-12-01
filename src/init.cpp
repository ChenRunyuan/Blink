/**
 * @file init.cpp
 * @brief 全局初始化与模块编排（组合根）
 * @details
 *   本文件是唯一把“被动功能模块”与“公共基础组件”装配起来的地方：
 *     - 硬件模块（led/key/buzzer/uart/wifi）只提供 Init + Tick，不注册任务；
 *     - 调度器（BlinkLoopSched）在此统一登记各模块的 Tick；
 *     - 日志与业务策略由 app_*.cpp 负责，硬件库内不包含 Serial/Log 代码。
 *
 *   这样每个模块都可以脱离本工程单独移植：只要外部每轮 loop 调用它的 Tick 即可。
 *   业务代码分布：
 *     - 按键行为装配  -> app_key.cpp
 *     - WiFi 提示音策略 -> app_wifi.cpp
 *     - 串口调试指令    -> app_cmd.cpp
 *     - LED 状态策略    -> app_led.cpp
 */

#include "init.h"

#include <Arduino.h>

#include "../device_config.h"   // 硬件引脚/电平/按键阈值/App 控件映射（统一外部配置）

#include "loop_sched.h"
#include "cmd.h"
#include "Log.h"

#include "uart.h"
#include "led.h"
#include "key.h"
#include "buzzer.h"
#include "wifi_manager.h"
#include "blinker_app.h"
#include "time_fmt.h"

#include "app_key.h"
#include "app_wifi.h"
#include "app_cmd.h"
#include "app_led.h"

/* ==================== 设备实例（多实例） ====================
 * 每路 LED / 按键各定义一个句柄；新增第二路时在这里再加一个句柄，
 * 并在 userInit() 中 Attach + 注册对应的 Tick 包装函数即可，无需改库。
 */
static LedHandle s_statusLed;   // 状态灯（WiFi/云端指示）
static KeyHandle s_bootKey;     // BOOT 按键
static BuzzerHandle s_buzzer;   // 提示音蜂鸣器
static UartHandle s_debugUart;  // 调试串口（Serial）

static void statusLedTick(void)   { Led_Tick(&s_statusLed); }
static void bootKeyTick(void)     { Key_Tick(&s_bootKey); }
static void buzzerTick(void)      { Buzzer_Tick(&s_buzzer); }
static void debugUartTick(void)   { UART_Tick(&s_debugUart); }

/**
 * @brief 把一个模块的 Tick 函数登记到主循环调度器
 * @param name 任务名（唯一）
 * @param fn   模块 Tick 函数
 */
static void registerTask(const char *name, LoopCallBack fn)
{
    LoopFunc_t f;
    f.LoopCallBack = fn;
    strncpy(f.funcName, name, sizeof(f.funcName) - 1);
    f.funcName[sizeof(f.funcName) - 1] = '\0';

    CbResult_t ret = registerLoopCallBack(f);
    if (ret != CB_OK)
    {
        // 表满/重复时任务会被静默丢弃，必须让日志暴露出来
        LOG_E("[init] 注册任务 %s 失败: %d", name, (int)ret);
    }
}

/**
 * @brief 用户初始化入口，按顺序初始化外设与功能模块
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
void userInit(void)
{
    /* ---- 串口：绑定调试串口 + 注入命令分发器 + 登记轮询任务 ---- */
    UART_Attach(&s_debugUart, &Serial, DEV_UART_BAUD);
    UART_SetLineHandler(&s_debugUart, Cmd_Dispatch); // uart 不再直接依赖 cmd，由应用层注入
    registerTask("UART_Task", debugUartTick);

    /* ---- LED：先装日志钩子，再按外部配置绑定状态灯实例 ---- */
    AppLed_AttachEvents(&s_statusLed);
    Led_Attach(&s_statusLed, DEV_LED_PIN, DEV_LED_ACTIVE_LEVEL);
    registerTask("ledStatusTask", statusLedTick);

    /* ---- 按键：按外部配置绑定 BOOT 按键实例 ---- */
    Key_Attach(&s_bootKey, DEV_KEY_PIN, DEV_KEY_ACTIVE_LEVEL, DEV_KEY_USE_PULLUP != 0,
               DEV_KEY_DEBOUNCE_MS, DEV_KEY_LONG_MS, DEV_KEY_DOUBLE_MS);
    registerTask("keyTask", bootKeyTick);

    /* ---- 蜂鸣器：按外部配置绑定实例 + 常驻相位推进任务（空闲时立即返回） ---- */
    Buzzer_Attach(&s_buzzer, DEV_BUZZER_PIN, DEV_BUZZER_ON_LEVEL, DEV_BUZZER_OFF_LEVEL,
                  DEV_BUZZER_ON_MS, DEV_BUZZER_OFF_MS);
    registerTask("buzzerLoopTask", buzzerTick);

    /* ---- 业务策略装配 ---- */
    registerTask("appLedStatus", AppLed_Task);   // LED 状态决策任务
    AppKey_Init(&s_bootKey, &s_statusLed, &s_buzzer); // 按键业务：按下响声/短按 LED/长按配网/双击上报
    AppWifiPolicy_Init(&s_buzzer);          // WiFi 提示音钩子：连上响 3 声
    registerTask("wifiStatusBeep", AppWifi_Task); // 未连接时每 3 秒提示

    /* ---- WiFi：初始化 + 登记后台推进任务 ---- */
    Wifi_Init();
    registerTask("wifiTask", Wifi_Tick);

    BlinkerApp_Init(&s_statusLed, &s_buzzer); // 点灯云：保存状态灯/蜂鸣器实例（不注册任务）
    registerTask("blinkerTask", BlinkerApp_Task);
    TimeFmt_Init(wifi_is_connected);        // 时间：启动 SNTP（UTC+8），网络状态由调用方注入

    AppCmd_Init(&s_statusLed, &s_buzzer);   // 串口指令：status/led/buzzer/wifi/wifiscan/wifiset...
}
