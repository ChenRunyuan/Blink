/**
 * @file key.h
 * @brief 按键模块（多实例句柄版，引脚/电平/阈值由调用方配置，支持短按/长按/双击/按下即时事件）
 * @details
 *   本模块驱动机械按键，把按键动作归纳为四种事件：
 *   按下即时（消抖确认按下的瞬间）、短按（松开并等双击窗口确认无第二下）、
 *   长按（按住达长按阈值）、双击（双击窗口内第二下按下松开）。
 *
 *   ==== 多实例用法（重要）====
 *   每个按键对应一个 KeyHandle（可静态定义，无堆分配）：
 *
 *     static KeyHandle s_key1;
 *     void setup() {
 *         Key_Attach(&s_key1, 0, LOW, true, 20, 1500, 400);
 *         Key_RegEvent(&s_key1, KEY_EVENT_SHORT, onShort);
 *     }
 *     void loop() { Key_Tick(&s_key1); }
 *
 *   需要第二个按键时，再定义一个 KeyHandle、调用 Key_Attach 并注册自己的回调即可，
 *   两个按键的事件、阈值和状态完全独立。
 *
 *   本模块不含任何默认业务行为，事件处理全部由外部通过 Key_RegEvent 注册。
 */
#ifndef __KEY_H__
#define __KEY_H__

#include <Arduino.h>

// 按键事件类型
#define KEY_EVENT_SHORT   0        // 短按
#define KEY_EVENT_LONG    1        // 长按
#define KEY_EVENT_DOUBLE  2        // 双击
#define KEY_EVENT_PRESS   3        // 按下即时（消抖确认按下的瞬间，用于即时反馈）
#define KEY_EVENT_MAX     4

typedef void (*KeyEventHandler)(void);

/**
 * @brief 单个按键实例的全部状态与配置
 * @note 由调用方静态定义并传给 Key_Attach；不要手工修改字段。
 */
typedef struct KeyHandle {
    uint8_t        pin;               // 信号脚
    uint8_t        active_level;      // 按下时的电平
    uint16_t       debounce_ms;       // 消抖稳定时间
    uint16_t       long_ms;           // 长按阈值
    uint16_t       double_ms;         // 双击窗口
    uint8_t        raw_last;          // 上次采样值（1=按下）
    uint32_t       raw_change_ms;     // 采样值最后变化时刻
    uint8_t        pressed;           // 消抖后的稳定状态
    uint32_t       press_start_ms;    // 本次按下起始时刻
    bool           long_fired;        // 本次按下是否已触发长按
    bool           wait_double;       // 已松开第一下，等待第二下
    uint32_t       release_ms;        // 第一下松开时刻
    KeyEventHandler handlers[KEY_EVENT_MAX]; // 事件回调表
} KeyHandle;

/**
 * @brief 绑定按键实例（保存配置并设置引脚模式，不注册任何任务）
 * @param key 按键实例
 * @param pin 按键信号脚（GPIO 编号）
 * @param activeLevel 按下时的电平：LOW=按下接 GND，HIGH=按下接 VCC
 * @param usePullup true=启用芯片内部上拉（INPUT_PULLUP），false=普通输入（外部已有上下拉）
 * @param debounceMs 消抖稳定时间（毫秒）
 * @param longMs 长按阈值（毫秒）
 * @param doubleMs 双击窗口（毫秒）
 */
void Key_Attach(KeyHandle *key, uint8_t pin, uint8_t activeLevel, bool usePullup,
                uint16_t debounceMs, uint16_t longMs, uint16_t doubleMs);
void Key_Tick(KeyHandle *key);     // 按键扫描：由外部每轮 loop 调用
void Key_RegEvent(KeyHandle *key, uint8_t event, KeyEventHandler handler); // NULL=清除

#endif //__KEY_H__
