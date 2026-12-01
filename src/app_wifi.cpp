/**
 * @file app_wifi.cpp
 * @brief WiFi 提示音策略实现
 * @details 依赖：wifi_manager（连接状态/连接钩子）、buzzer。任务由 init.cpp 登记。
 */

#include "app_wifi.h"

#include <Arduino.h>

#include "wifi_manager.h"
#include "buzzer.h"

static BuzzerHandle *s_buzzer = NULL;   // 提示音蜂鸣器实例（由 AppWifiPolicy_Init 注入）

/**
 * @brief WiFi 连接成功时的提示音回调，响三声蜂鸣
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static void on_wifi_connected_beep(void)
{
    buzzer_beep(s_buzzer, 2000, 3);
}

static uint32_t s_last_status_beep = 0;

/**
 * @brief WiFi 状态提示音循环任务：连接成功静默、未连接时每 3 秒嘀一声
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
void AppWifi_Task(void)
{
    // 配网模式下 WiFi 本来就不会连上，不能因此每 3 秒响一次
    if (Wifi_IsConfigMode())
    {
        s_last_status_beep = millis();
        return;
    }

    if (wifi_is_connected())
    {
        s_last_status_beep = millis();   // 连上期间不计时；断开后从 0 重新等 3 秒
        return;
    }
    if (Wifi_IsConnecting()) return;     // 正在尝试连接（开机握手阶段）→ 静默
    if (buzzer_is_busy(s_buzzer)) return;        // 正在响就别叠加
    if (millis() - s_last_status_beep >= 3000)
    {
        buzzer_beep(s_buzzer, 2000, 1);            // 单声短“嘀”
        s_last_status_beep = millis();
    }
}

/**
 * @brief 绑定提示音蜂鸣器实例并注册 WiFi 连接成功钩子（任务由 init.cpp 统一登记）
 * @param buzzer 蜂鸣器实例
 * @author cry
 * @date 2026-12-01
 * @version 1.1
 */
void AppWifiPolicy_Init(BuzzerHandle *buzzer)
{
    s_buzzer = buzzer;
    Wifi_RegConnectHook(on_wifi_connected_beep);
}
