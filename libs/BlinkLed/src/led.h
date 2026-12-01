/**
 * @file led.h
 * @brief LED 驱动（多实例句柄版，引脚与点亮电平由调用方配置，只负责“怎么亮”）
 * @details
 *   本模块只提供底层灯效：
 *     - 上电自检：3 短闪 + 1 长闪（约 1.6s）
 *     - 双短闪、慢闪、快闪、失败闪烁、呼吸灯
 *   具体“什么时候用哪种灯效”由应用层（app_led）根据业务状态决定。
 *
 *   ==== 多实例用法（重要）====
 *   每个 LED 对应一个 LedHandle（可静态定义，无堆分配）：
 *
 *     static LedHandle s_led1;
 *     void setup() { Led_Attach(&s_led1, 2, HIGH); }
 *     void loop()  { Led_Tick(&s_led1); }
 *
 *   需要第二路 LED 时，再定义一个 LedHandle 并调用 Led_Attach 即可；
 *   库内没有全局静态状态，多路 LED 互不干扰。
 *
 *   本库不依赖任何调度器，也不直接打印日志：
 *     - 灯效推进由外部每轮 loop 调用 Led_Tick(&led)；
 *     - 需要记录事件时通过 Led_SetEventHook(&led, hook) 注入回调。
 */
#ifndef __LED_H__
#define __LED_H__

#include <Arduino.h>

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

/**
 * @brief 单个 LED 实例的全部状态
 * @note 由调用方静态定义并传给 Led_Attach；不要手工修改字段。
 */
typedef struct LedHandle {
    uint8_t        pin;               // 信号脚
    bool           active_high;       // true=高电平点亮
    bool           manual;            // 是否被手动接管
    bool           logical_on;        // 手动接管时的逻辑开关
    uint8_t        level;             // 当前逻辑占空比 0..255
    LedPattern_t   pattern;           // 当前灯效
    bool           boot_done;         // 上电自检是否完成
    float          phase;             // 呼吸灯相位
    uint32_t       last_breath_ms;    // 上次呼吸刷新时刻
    const uint16_t *pat;              // 当前节奏表
    uint8_t        pat_len;           // 节奏步数
    bool           pat_loop;          // 是否循环
    uint8_t        pat_step;          // 当前步
    uint32_t       pat_step_start_ms; // 当前步开始时刻
    LedEventHook   event_hook;        // 可选事件回调
} LedHandle;

void Led_Attach(LedHandle *led, uint8_t pin, uint8_t activeLevel); // 绑定引脚/电平并启动上电自检
void Led_Tick(LedHandle *led);              // 灯效推进：由外部每轮 loop 调用
void Led_SetEventHook(LedHandle *led, LedEventHook hook); // 注入事件回调
bool Led_SetPattern(LedHandle *led, LedPattern_t pattern); // 切换灯效；false=当前不能切换
void Led_ManualSet(LedHandle *led, bool on);  // 手动接管：true=常亮，false=常灭
bool Led_ManualToggle(LedHandle *led);        // 翻转并接管，返回翻转后的状态
void Led_ManualRelease(LedHandle *led);       // 释放接管，恢复自动灯效
bool Led_IsManual(const LedHandle *led);      // 是否手动接管
bool Led_IsOn(const LedHandle *led);          // 手动接管时的逻辑开关状态
bool Led_IsBooting(const LedHandle *led);     // 是否仍在自检

#endif //__LED_H__
