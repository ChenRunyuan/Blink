/**
 * @file app_key.cpp
 * @brief 按键应用行为实现
 * @details 本文件只负责“按键事件发生后要做什么”，不负责按键扫描和消抖。
 *          依赖：key（事件来源）、led、buzzer、blinker_app、wifi_manager。
 */

#include "app_key.h"

#include "key.h"
#include "led.h"
#include "buzzer.h"
#include "blinker_app.h"
#include "wifi_manager.h"

static LedHandle *s_led = NULL;          // 主按键控制的状态灯实例
static BuzzerHandle *s_buzzer = NULL;    // 按键提示音实例

/**
 * @brief 按键按下即时反馈，响一声蜂鸣提示
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static void on_key_press_beep(void)
{
    buzzer_beep(s_buzzer, 2000, 1);
}

/**
 * @brief 按键短按：翻转 LED（手动接管），同步 App 开关状态并上报“短按”事件
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static void on_key_short_led(void)
{
    bool on = Led_ManualToggle(s_led);  // 翻转并取得翻转后的真实状态
    BlinkerApp_NotifyLedState(on);      // 同步 App 的 btn-led 开关
    BlinkerApp_NotifyKeyEvent("短按");
}

/**
 * @brief 按键长按：上报“长按”事件后进入 WiFi 配网模式
 * @details 先释放 LED 手动接管，确保配网灯效（双短闪）可见。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static void on_key_long_reprovision(void)
{
    BlinkerApp_NotifyKeyEvent("长按");
    Led_ManualRelease(s_led);
    BlinkerApp_NotifyLedState(false);   // 释放手动接管，App 开关同步为关
    Wifi_StartConfigMode();
}

/**
 * @brief 按键双击：上报“双击”事件到点灯 App
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static void on_key_double_report(void)
{
    BlinkerApp_NotifyKeyEvent("双击");
}

/**
 * @brief 注册按键事件回调
 * @param key 按键实例
 * @param led 该按键控制的状态灯实例
 * @param buzzer 按键提示音实例
 * @author cry
 * @date 2026-12-01
 * @version 1.2
 */
void AppKey_Init(KeyHandle *key, LedHandle *led, BuzzerHandle *buzzer)
{
    s_led    = led;
    s_buzzer = buzzer;

    Key_RegEvent(key, KEY_EVENT_PRESS,  on_key_press_beep);       // 按下即响 1 声
    Key_RegEvent(key, KEY_EVENT_SHORT,  on_key_short_led);        // 短按翻转 LED + 上报 App
    Key_RegEvent(key, KEY_EVENT_LONG,   on_key_long_reprovision); // 长按上报 + 进入配网
    Key_RegEvent(key, KEY_EVENT_DOUBLE, on_key_double_report);    // 双击上报 App
}
