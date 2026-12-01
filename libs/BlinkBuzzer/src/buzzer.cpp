/**
 * @file buzzer.cpp
 * @brief 蜂鸣器模块实现（多实例句柄版，有源蜂鸣器，按次数响）
 * @details
 *   每个 BuzzerHandle 保存一路蜂鸣器的配置与播放状态，多个蜂鸣器互不干扰。
 *   Buzzer_Tick(&bz) 负责“按次数响”的响/静相位切换与计数。
 *   不依赖任何调度器，由外部每轮 loop 调用 Buzzer_Tick(&bz)。
 */

#include "buzzer.h"

#include <string.h>

/**
 * @brief 根据实例配置的极性驱动蜂鸣器引脚（内部辅助）
 * @param on true=响，false=静音
 */
static void drive(BuzzerHandle *bz, bool on)
{
    digitalWrite(bz->pin, on ? bz->on_level : bz->off_level);
}

/**
 * @brief 蜂鸣器相位推进：负责“按次数响”的响/静切换与计数
 * @note 由外部每轮 loop 调用；指定实例没有待播放的提示音时立即返回。
 */
void Buzzer_Tick(BuzzerHandle *bz)
{
    if (bz == NULL || !bz->beeping) return;
    // 回绕安全：无符号减法再转有符号判断，millis() 跨 49.7 天回绕也正确
    if ((long)(millis() - bz->end_ms) < 0) return;   // 还没到切换时刻，先等着

    if (bz->on_phase)
    {
        // 这一声结束 -> 静音，准备下一声
        drive(bz, false);
        bz->on_phase = false;
        bz->end_ms   = millis() + bz->off_ms;
        bz->left--;
        if (bz->left == 0)                      // 全部响完，自动收工
        {
            bz->beeping = false;
        }
    }
    else
    {
        // 静音结束 -> 开始下一声
        drive(bz, true);
        bz->on_phase = true;
        bz->end_ms   = millis() + bz->on_ms;
    }
}

/**
 * @brief 响指定次数（登记状态，实际相位由 Buzzer_Tick 推进）
 * @param bz 蜂鸣器实例
 * @param freq 频率（有源蜂鸣器无意义，可随意填写）
 * @param times 要响的次数
 */
void buzzer_beep(BuzzerHandle *bz, unsigned int freq, unsigned int times)
{
    (void)freq;
    if (bz == NULL || times == 0) return;

    bz->left     = times;
    bz->on_phase = true;
    bz->beeping  = true;
    bz->end_ms   = millis() + bz->on_ms;
    drive(bz, true);                // 立刻响第一声
}

/**
 * @brief 查询指定实例是否有“按次数响”的任务正在播放
 * @return 正在响返回 true，否则返回 false
 */
bool buzzer_is_busy(const BuzzerHandle *bz)
{
    return (bz != NULL) && bz->beeping;
}

/**
 * @brief 绑定蜂鸣器实例（保存配置、配置引脚为输出并静音）
 * @note 可对多个 BuzzerHandle 分别调用，实现多路蜂鸣器。
 */
void Buzzer_Attach(BuzzerHandle *bz, uint8_t pin, uint8_t onLevel, uint8_t offLevel,
                   uint16_t onMs, uint16_t offMs)
{
    if (bz == NULL) return;

    memset(bz, 0, sizeof(*bz));
    bz->pin       = pin;
    bz->on_level  = onLevel;
    bz->off_level = offLevel;
    bz->on_ms     = onMs;
    bz->off_ms    = offMs;

    pinMode(bz->pin, OUTPUT);
    drive(bz, false);                          // 初始静音
}
