/**
 * @file key.cpp
 * @brief 按键模块实现（按下即时/短按/长按/双击检测，纯事件分发）
 * @details
 *   实现 key.h 的接口：对 BOOT0/FLASH 按键做消抖与事件判定（按下即时/短按/长按/双击），
 *   Key_Tick 检测按键并经 key_fire 分发事件。本模块不含任何默认业务行为（不依赖 LED/蜂鸣器/调度器），
 *   事件处理函数全部由外部通过 Key_RegEvent 注册；扫描由外部每轮 loop 调用 Key_Tick 驱动。
 *   依赖 key.h。
 */

#include "key.h"

#define KEY_DEBOUNCE_MS  20        // 消抖稳定时间(ms)
#define KEY_LONG_MS      1500      // 长按阈值(ms)：按住达到此时长触发长按
#define KEY_DOUBLE_MS    400       // 双击窗口(ms)：两下间隔小于此值算双击

// ---------- 内部状态 ----------
static uint8_t  g_raw_last       = 0;     // 上一次采样值（1=按下）
static uint32_t g_raw_change_ms  = 0;     // 采样值最后一次变化的时刻
static uint8_t  g_pressed        = 0;     // 消抖后的稳定按下状态（1=按下）
static uint32_t g_press_start_ms = 0;     // 本次按下的起始时刻
static bool     g_long_fired     = false; // 本次按下是否已触发过长按
static bool     g_wait_double    = false; // 已松开第一下，正等待第二下（双击窗口内）
static uint32_t g_release_ms     = 0;     // 第一下松开的时刻

// 事件处理表：默认全空，由外部用 Key_RegEvent 注册
static KeyEventHandler g_handlers[KEY_EVENT_MAX] = {0};

/**
 * @brief 读取按键电平（低电平有效，内部辅助）
 * @return 按下返回 1，否则返回 0
 */
static uint8_t key_read(void)
{
    return (digitalRead(KEY_PIN) == LOW) ? 1 : 0;
}

/**
 * @brief 分发按键事件给已注册的处理函数（内部辅助）
 * @param event 按键事件类型（KEY_EVENT_*）
 */
static void key_fire(uint8_t event)
{
    if (event >= KEY_EVENT_MAX) return;
    if (g_handlers[event] != NULL) g_handlers[event]();
}

/**
 * @brief 注册指定按键事件的处理函数（传 NULL 清除该事件处理）
 * @param event 按键事件类型（KEY_EVENT_*）
 * @param handler 事件处理函数指针（NULL 表示清除）
 */
void Key_RegEvent(uint8_t event, KeyEventHandler handler)
{
    if (event >= KEY_EVENT_MAX) return;
    g_handlers[event] = handler;
}

/**
 * @brief 按键扫描一步：消抖并判定短按/长按/双击/按下即时事件
 * @note 由外部每轮 loop 调用；本函数不阻塞、不注册任务。
 */
void Key_Tick(void)
{
    uint32_t now = millis();
    uint8_t raw = key_read();

    // 1) 消抖：采样值有变化，记录变化时刻，等它稳定
    if (raw != g_raw_last)
    {
        g_raw_last = raw;
        g_raw_change_ms = now;
        return;
    }

    // 2) 采样值稳定 KEY_DEBOUNCE_MS 且与当前确认状态不同 -> 状态切换
    if ((raw != g_pressed) && (now - g_raw_change_ms >= KEY_DEBOUNCE_MS))
    {
        g_pressed = raw;
        if (g_pressed)
        {
            // 按下：记录起始时刻，复位长按标志；并派发“按下即时”事件
            g_press_start_ms = now;
            g_long_fired = false;
            key_fire(KEY_EVENT_PRESS);       // 按下即派发，不再等松手
        }
        else if (g_long_fired)
        {
            // 长按后松开：不再参与短按/双击判定
            g_wait_double = false;
        }
        else if (g_wait_double)
        {
            // 双击窗口内松开第二下 -> 双击
            g_wait_double = false;
            key_fire(KEY_EVENT_DOUBLE);
        }
        else
        {
            // 第一下短按松开：先不急着报短按，等等看有没有第二下
            g_wait_double = true;
            g_release_ms = now;
        }
    }

    // 3) 长按判定：按住达到阈值触发一次
    if (g_pressed && !g_long_fired && (now - g_press_start_ms >= KEY_LONG_MS))
    {
        g_long_fired = true;
        g_wait_double = false;
        key_fire(KEY_EVENT_LONG);
    }

    // 4) 双击窗口超时：松手状态下等不到第二下 -> 按短按处理
    if (g_wait_double && !g_pressed && (now - g_release_ms >= KEY_DOUBLE_MS))
    {
        g_wait_double = false;
        key_fire(KEY_EVENT_SHORT);
    }
}

/**
 * @brief 初始化按键（配置引脚为输入上拉）
 * @note 只做硬件初始化；扫描由外部调用 Key_Tick 驱动。
 */
void Key_Init(void)
{
    pinMode(KEY_PIN, INPUT_PULLUP);
}
