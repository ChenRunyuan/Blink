/**
 * @file key.cpp
 * @brief 按键模块实现（多实例句柄版：按下即时/短按/长按/双击检测，纯事件分发）
 * @details
 *   每个 KeyHandle 保存一路按键的配置、采样状态与回调表，多个按键互不干扰。
 *   本模块不含任何固定硬件定义，也不含默认业务行为。
 *   扫描由外部每轮 loop 调用 Key_Tick(&key) 驱动。
 */

#include "key.h"

#include <string.h>

/**
 * @brief 读取按键电平（按实例配置的有效电平判定，内部辅助）
 * @return 按下返回 1，否则返回 0
 */
static uint8_t key_read(const KeyHandle *key)
{
    return (digitalRead(key->pin) == key->active_level) ? 1 : 0;
}

/**
 * @brief 分发按键事件给该实例已注册的处理函数（内部辅助）
 * @param event 按键事件类型（KEY_EVENT_*）
 */
static void key_fire(KeyHandle *key, uint8_t event)
{
    if (event >= KEY_EVENT_MAX) return;
    if (key->handlers[event] != NULL) key->handlers[event]();
}

/**
 * @brief 注册指定按键事件的处理函数（传 NULL 清除该事件处理）
 */
void Key_RegEvent(KeyHandle *key, uint8_t event, KeyEventHandler handler)
{
    if (key == NULL || event >= KEY_EVENT_MAX) return;
    key->handlers[event] = handler;
}

/**
 * @brief 按键扫描一步：消抖并判定短按/长按/双击/按下即时事件
 * @note 由外部每轮 loop 调用；本函数不阻塞、不注册任务。
 */
void Key_Tick(KeyHandle *key)
{
    if (key == NULL) return;

    uint32_t now = millis();
    uint8_t raw = key_read(key);

    // 1) 消抖：采样值有变化，记录变化时刻，等它稳定
    if (raw != key->raw_last)
    {
        key->raw_last = raw;
        key->raw_change_ms = now;
        return;
    }

    // 2) 采样值稳定 debounce_ms 且与当前确认状态不同 -> 状态切换
    if ((raw != key->pressed) && (now - key->raw_change_ms >= key->debounce_ms))
    {
        key->pressed = raw;
        if (key->pressed)
        {
            // 按下：记录起始时刻，复位长按标志；并派发“按下即时”事件
            key->press_start_ms = now;
            key->long_fired = false;
            key_fire(key, KEY_EVENT_PRESS);       // 按下即派发，不再等松手
        }
        else if (key->long_fired)
        {
            // 长按后松开：不再参与短按/双击判定
            key->wait_double = false;
        }
        else if (key->wait_double)
        {
            // 双击窗口内松开第二下 -> 双击
            key->wait_double = false;
            key_fire(key, KEY_EVENT_DOUBLE);
        }
        else
        {
            // 第一下短按松开：先不急着报短按，等等看有没有第二下
            key->wait_double = true;
            key->release_ms = now;
        }
    }

    // 3) 长按判定：按住达到阈值触发一次
    if (key->pressed && !key->long_fired &&
        (now - key->press_start_ms >= key->long_ms))
    {
        key->long_fired = true;
        key->wait_double = false;
        key_fire(key, KEY_EVENT_LONG);
    }

    // 4) 双击窗口超时：松手状态下等不到第二下 -> 按短按处理
    if (key->wait_double && !key->pressed &&
        (now - key->release_ms >= key->double_ms))
    {
        key->wait_double = false;
        key_fire(key, KEY_EVENT_SHORT);
    }
}

/**
 * @brief 绑定按键实例（保存配置、清空状态并设置引脚模式）
 * @note 可对多个 KeyHandle 分别调用，实现多路按键；只做硬件初始化，扫描由 Key_Tick 驱动。
 */
void Key_Attach(KeyHandle *key, uint8_t pin, uint8_t activeLevel, bool usePullup,
                uint16_t debounceMs, uint16_t longMs, uint16_t doubleMs)
{
    if (key == NULL) return;

    memset(key, 0, sizeof(*key));
    key->pin          = pin;
    key->active_level = activeLevel;
    key->debounce_ms  = debounceMs;
    key->long_ms      = longMs;
    key->double_ms    = doubleMs;

    pinMode(key->pin, usePullup ? INPUT_PULLUP : INPUT);
}
