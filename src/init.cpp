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
    /* ---- 串口：初始化 + 注入命令分发器 + 登记轮询任务 ---- */
    UART_Init(115200);
    UART_SetLineHandler(Cmd_Dispatch);      // uart 不再直接依赖 cmd，由应用层注入
    registerTask("UART_Task", UART_Tick);

    /* ---- LED：先装日志钩子，再初始化（自检开始日志属于应用层） ---- */
    AppLed_AttachEvents();
    Led_Init();
    registerTask("ledStatusTask", Led_Tick);

    /* ---- 按键：初始化 + 登记扫描任务 ---- */
    Key_Init();
    registerTask("keyTask", Key_Tick);

    /* ---- 蜂鸣器：初始化 + 常驻相位推进任务（空闲时立即返回） ---- */
    Buzzer_Init();
    registerTask("buzzerLoopTask", Buzzer_Tick);

    /* ---- 业务策略装配 ---- */
    registerTask("appLedStatus", AppLed_Task);   // LED 状态决策任务
    AppKey_Init();                          // 按键业务：按下响声/短按 LED/长按配网/双击上报
    AppWifiPolicy_Init();                   // WiFi 提示音钩子：连上响 3 声
    registerTask("wifiStatusBeep", AppWifi_Task); // 未连接时每 3 秒提示

    /* ---- WiFi：初始化 + 登记后台推进任务 ---- */
    Wifi_Init();
    registerTask("wifiTask", Wifi_Tick);

    BlinkerApp_Init();                      // 点灯云：读取连接前提（不注册任务）
    registerTask("blinkerTask", BlinkerApp_Task);
    TimeFmt_Init(wifi_is_connected);        // 时间：启动 SNTP（UTC+8），网络状态由调用方注入

    AppCmd_Init();                          // 串口指令：status/led/buzzer/wifi/wifiscan/wifiset...
}
