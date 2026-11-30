/**
 * @file led.h
 * @brief LED 驱动（GPIO2 板载 LED，只负责“怎么亮”，不判断业务状态）
 * @details
 *   本模块只提供底层灯效：
 *     - 上电自检：3 短闪 + 1 长闪（约 1.6s）
 *     - 双短闪、慢闪、快闪、失败闪烁、呼吸灯
 *   具体“什么时候用哪种灯效”由应用层（app_led）根据 WiFi/云端状态决定。
 *   手动控制（App 或按键短按）仍由本模块接管，保持常亮/常灭。
 *
 *   ==== 解耦约定（重要）====
 *   本库不依赖任何调度器，也不直接打印日志：
 *     - 不使用 loop_sched；灯效推进由外部每轮 loop 调用 Led_Tick()；
 *     - 需要记录“自检开始/完成、手动接管”等事件时，由外部通过
 *       Led_SetEventHook() 注入回调，库本身不包含 Serial/Log 代码。
 *   这样本库可以单独复制到任意 Arduino/ESP32 工程使用。
 */

#ifndef __LED_H__
#define __LED_H__

#include <Arduino.h>

#ifndef LED_PIN
    #define LED_PIN 2      // ESP32 板载 LED 通常接 GPIO2
#endif

/** @brief 通用灯效（不包含业务含义） */
typedef enum {
    LED_PATTERN_OFF = 0,       // 常灭
    LED_PATTERN_SELF_TEST,     // 上电自检：3 短闪 + 1 长闪
    LED_PATTERN_DOUBLE_BLINK,  // 双短闪 + 长灭
    LED_PATTERN_SLOW_BLINK,    // 1Hz 慢闪
    LED_PATTERN_FAIL_BLINK,    // 4 短闪 + 长灭
    LED_PATTERN_FAST_BLINK,    // 2Hz 快闪
    LED_PATTERN_BREATH         // 呼吸灯
} LedPattern_t;

/**
 * @brief LED 模块向外发出的事件（用于日志/统计，库本身不打印）
 * @details 外部可用 Led_SetEventHook 注册回调，把事件转成自己的日志或 UI。
 */
typedef enum {
    LED_EVENT_BOOT_START = 0,  // 上电自检开始
    LED_EVENT_BOOT_DONE,       // 上电自检完成，进入状态指示
    LED_EVENT_MANUAL_ON,       // 手动接管：常亮
    LED_EVENT_MANUAL_OFF       // 手动接管：常灭
} LedEvent_t;

/** @brief LED 事件回调原型（可选注入，传 NULL 取消） */
typedef void (*LedEventHook)(LedEvent_t event);

void Led_Init(void);              // 配置 GPIO，启动上电自检（不注册任何任务）
void Led_Tick(void);              // 灯效推进：由外部每轮 loop 调用（约 10ms 一次即可）
void Led_SetEventHook(LedEventHook hook); // 注入事件回调（日志等由外部实现）
bool Led_SetPattern(LedPattern_t pattern); // 切换灯效；返回 true=已应用/已是目标，false=当前不能切换
void Led_ManualSet(bool on);      // 手动接管 LED：true=常亮，false=常灭
bool Led_ManualToggle(void);      // 手动翻转 LED 并接管，返回翻转后的状态
void Led_ManualRelease(void);     // 释放手动接管，恢复自动灯效
bool Led_IsManual(void);          // 当前是否处于手动接管状态
bool Led_IsOn(void);              // 手动接管时的逻辑开关状态（自动灯效返回 false）
bool Led_IsBooting(void);         // 是否仍在上电自检阶段

#endif //__LED_H__
