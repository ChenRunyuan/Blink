/**
 * @file app_led.cpp
 * @brief LED 状态策略实现
 * @details 本文件把 WiFi/云端状态映射到 led 驱动提供的通用灯效：
 *          - 配网模式          -> 双短闪
 *          - WiFi 连接中       -> 1Hz 慢闪
 *          - WiFi 连接失败     -> 4 短闪
 *          - WiFi 已连、云端未连 -> 2Hz 快闪
 *          - WiFi + 云端均连   -> 呼吸灯
 *          依赖：led、wifi_manager、blinker_app、Log。任务由 init.cpp 登记。
 */

#include "app_led.h"

#include "led.h"
#include "wifi_manager.h"
#include "blinker_app.h"
#include "Log.h"

static LedHandle *s_led = NULL;   // 状态灯实例（由 init.cpp 注入）

static LedPattern_t s_last_reported = (LedPattern_t)-1;

#define APP_LED_WIFI_LOST_GRACE_MS 3000UL   // 已连接后短暂掉线的宽限期

static bool     s_wifi_was_connected = false; // 是否曾经连上过 WiFi
static uint32_t s_wifi_lost_ms = 0;           // 本次掉线开始时刻

/**
 * @brief 根据 WiFi/云端状态选择目标灯效
 * @return 目标灯效
 * @details
 *   已经连上过 WiFi、随后突然读不到连接状态时，先给 3 秒宽限期，
 *   期间继续显示“连接中”，避免 Blinker.begin 等瞬时抖动误报“WiFi 连接失败”。
 *   超过宽限期仍不可用，才显示 4 短闪失败灯效。
 * @author cry
 * @date 2026-11-30
 * @version 1.1
 */
static LedPattern_t detect_pattern(void)
{
    uint32_t now = millis();

    if (Wifi_IsConfigMode())
    {
        s_wifi_was_connected = false;
        s_wifi_lost_ms = 0;
        return LED_PATTERN_DOUBLE_BLINK;
    }

    // 云端已连上说明网络链路是通的；即使 WiFi.status() 瞬间抖动，也保持呼吸灯，
    // 避免“已经接入云端，LED 又退回连接中/失败”的倒序观感。
    if (BlinkerApp_IsConnected())
    {
        s_wifi_was_connected = true;
        s_wifi_lost_ms = 0;
        return LED_PATTERN_BREATH;
    }

    if (wifi_is_connected())
    {
        s_wifi_was_connected = true;
        s_wifi_lost_ms = 0;
        return LED_PATTERN_FAST_BLINK;
    }

    // 曾经连上过，现在读不到连接状态：先进入宽限期，不立刻报失败
    if (s_wifi_was_connected)
    {
        if (s_wifi_lost_ms == 0)
        {
            s_wifi_lost_ms = now;
        }
        if ((uint32_t)(now - s_wifi_lost_ms) < APP_LED_WIFI_LOST_GRACE_MS)
        {
            return LED_PATTERN_SLOW_BLINK;
        }
    }

    return Wifi_IsConnecting() ? LED_PATTERN_SLOW_BLINK : LED_PATTERN_FAIL_BLINK;
}

/**
 * @brief 打印灯效对应的业务含义（仅在状态变化时打印）
 * @param pattern 当前灯效
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static void log_pattern(LedPattern_t pattern)
{
    switch (pattern)
    {
    case LED_PATTERN_DOUBLE_BLINK:
        LOG_I("[led] 状态灯：配网模式（双短闪）");
        break;
    case LED_PATTERN_SLOW_BLINK:
        LOG_I("[led] 状态灯：WiFi 连接中（1Hz 慢闪）");
        break;
    case LED_PATTERN_FAIL_BLINK:
        LOG_I("[led] 状态灯：WiFi 连接失败（4 短闪）");
        break;
    case LED_PATTERN_FAST_BLINK:
        LOG_I("[led] 状态灯：WiFi 已连、云端未连（2Hz 快闪）");
        break;
    case LED_PATTERN_BREATH:
        LOG_I("[led] 状态灯：WiFi + 云端正常（呼吸灯）");
        break;
    case LED_PATTERN_OFF:
        LOG_I("[led] 状态灯：关闭");
        break;
    default:
        break;
    }
}

/**
 * @brief LED 驱动事件 → 日志（库本身不打印，由应用层决定输出）
 * @param event LED 事件
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static void log_led_event(LedEvent_t event)
{
    switch (event)
    {
    case LED_EVENT_BOOT_START:
        LOG_I("[led] 上电自检：3 短闪 + 1 长闪");
        break;
    case LED_EVENT_BOOT_DONE:
        LOG_I("[led] 上电自检完成，进入状态指示");
        break;
    case LED_EVENT_MANUAL_ON:
        LOG_I("[led] 手动接管：常亮");
        break;
    case LED_EVENT_MANUAL_OFF:
        LOG_I("[led] 手动接管：常灭");
        break;
    default:
        break;
    }
}

/**
 * @brief 绑定状态灯实例并安装事件日志钩子
 * @param led 状态灯实例
 * @details 必须在 Led_Attach 之前调用，才能收到“上电自检开始”事件。
 * @author cry
 * @date 2026-12-01
 * @version 1.1
 */
void AppLed_AttachEvents(LedHandle *led)
{
    s_led = led;
    Led_SetEventHook(s_led, log_led_event);
}

/**
 * @brief LED 状态决策循环任务
 * @details 每轮根据 WiFi/云端状态选择灯效；手动接管或自检中时 Led_SetPattern 返回 false，
 *          这里不更新日志，避免“灯还在自检，日志已经报正常”的错觉。
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
void AppLed_Task(void)
{
    if (s_led == NULL || Led_IsManual(s_led))
    {
        return;
    }

    LedPattern_t want = detect_pattern();
    if (!Led_SetPattern(s_led, want))
    {
        return;
    }

    if (want != s_last_reported)
    {
        log_pattern(want);
        s_last_reported = want;
    }
}


