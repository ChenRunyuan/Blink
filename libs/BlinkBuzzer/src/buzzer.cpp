/**
 * @file buzzer.cpp
 * @brief 蜂鸣器模块实现（有源蜂鸣器，按次数响）
 * @details
 *   实现 buzzer.h 的接口：用单 GPIO 驱动有源蜂鸣器，Buzzer_Tick 负责“按次数响”的
 *   响/静 相位切换与计数。不依赖任何调度器，由外部每轮 loop 调用 Buzzer_Tick。
 *   依赖 buzzer.h。
 */

#include "buzzer.h"

// ---------- 内部状态 ----------
static bool         g_beeping   = false; // 是否有“按次数响”的任务在跑
static bool         g_on_phase  = false; // 当前这一声是“响”还是“静”
static unsigned int g_left      = 0;     // 还剩几声没响完
static unsigned long g_end_ms   = 0;     // 当前相位（响/静）结束的时间戳

/**
 * @brief 根据极性驱动蜂鸣器引脚（内部辅助）
 * @param on true=响，false=静音
 */
static void drive(bool on)
{
    digitalWrite(BUZZER_PIN, on ? BUZZER_ON_LEVEL : BUZZER_OFF_LEVEL);
}

/**
 * @brief 蜂鸣器相位推进：负责“按次数响”的响/静切换与计数
 * @note 由外部每轮 loop 调用；没有待播放的提示音时立即返回。
 */
void Buzzer_Tick(void)
{
    if (!g_beeping) return;
    // 回绕安全：无符号减法再转有符号判断，millis() 跨 49.7 天回绕也正确
    if ((long)(millis() - g_end_ms) < 0) return;   // 还没到切换时刻，先等着

    if (g_on_phase)
    {
        // 这一声结束 -> 静音，准备下一声
        drive(false);
        g_on_phase = false;
        g_end_ms   = millis() + BUZZER_OFF_MS;
        g_left--;
        if (g_left == 0)                      // 全部响完，自动收工
        {
            g_beeping = false;
        }
    }
    else
    {
        // 静音结束 -> 开始下一声
        drive(true);
        g_on_phase = true;
        g_end_ms   = millis() + BUZZER_ON_MS;
    }
}

/**
 * @brief 响指定次数（登记状态，实际相位由 Buzzer_Tick 推进）
 * @param freq 频率（有源蜂鸣器无意义，可随意填写）
 * @param times 要响的次数
 */
void buzzer_beep(unsigned int freq, unsigned int times)
{
    (void)freq;
    if (times == 0) return;
    g_left     = times;
    g_on_phase = true;
    g_beeping  = true;
    g_end_ms   = millis() + BUZZER_ON_MS;
    drive(true);                // 立刻响第一声
}

/**
 * @brief 查询是否有“按次数响”的任务正在播放
 * @return 正在响返回 true，否则返回 false
 */
bool buzzer_is_busy(void)
{
    return g_beeping;
}

/**
 * @brief 初始化蜂鸣器（配置引脚为输出并静音）
 */
void Buzzer_Init(void)
{
    pinMode(BUZZER_PIN, OUTPUT);
    drive(false);                              // 初始静音
}
