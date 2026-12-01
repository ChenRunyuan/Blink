/**
 * @file buzzer.h
 * @brief 蜂鸣器模块（多实例句柄版，有源蜂鸣器，单 GPIO 驱动，“响 N 声”非阻塞）
 * @details
 *   每个蜂鸣器对应一个 BuzzerHandle（可静态定义，无堆分配）：
 *
 *     static BuzzerHandle s_buzzer;
 *     void setup() { Buzzer_Attach(&s_buzzer, 19, LOW, HIGH, 100, 100); }
 *     void loop()  { Buzzer_Tick(&s_buzzer); }
 *
 *   多个蜂鸣器可各自独立响/停，互不干扰。
 *   本模块不依赖调度器：buzzer_beep 只登记“要响几声”，相位切换由外部每轮 loop
 *   调用 Buzzer_Tick(&buzzer) 推进。
 *
 *   引脚、触发电平与每声响/静时长全部由 Buzzer_Attach 参数传入，库内不含固定硬件配置。
 */
#ifndef __BUZZER_H__
#define __BUZZER_H__

#include <Arduino.h>

/**
 * @brief 单个蜂鸣器实例的配置与播放状态
 * @note 由调用方静态定义并传给 Buzzer_Attach；不要手工修改字段。
 */
typedef struct BuzzerHandle {
    uint8_t        pin;         // 信号脚
    uint8_t        on_level;    // 响时的电平
    uint8_t        off_level;   // 静音时的电平
    uint16_t       on_ms;       // 每声响的时长
    uint16_t       off_ms;      // 两声之间的静音时长
    bool           beeping;     // 是否有“按次数响”的任务在跑
    bool           on_phase;    // 当前是响相位还是静相位
    unsigned int   left;        // 还剩几声
    unsigned long  end_ms;      // 当前相位结束时刻
} BuzzerHandle;

/**
 * @brief 绑定蜂鸣器实例（保存配置、配置引脚为输出并静音，不注册任何任务）
 * @param bz 蜂鸣器实例
 * @param pin 蜂鸣器信号脚（GPIO 编号）
 * @param onLevel “响”时的电平（LOW 低电平触发 / HIGH 高电平触发）
 * @param offLevel “静音”时的电平，通常与 onLevel 相反
 * @param onMs 每声“响”的持续时长（毫秒）
 * @param offMs 两声之间的“静”间隔（毫秒）
 */
void Buzzer_Attach(BuzzerHandle *bz, uint8_t pin, uint8_t onLevel, uint8_t offLevel,
                   uint16_t onMs, uint16_t offMs);
void Buzzer_Tick(BuzzerHandle *bz);  // 相位推进：由外部每轮 loop 调用

void buzzer_beep(BuzzerHandle *bz, unsigned int freq, unsigned int times); // 响 N 声（freq 对有源蜂鸣器无意义）
bool buzzer_is_busy(const BuzzerHandle *bz);  // 是否正在播放（配网提示音防叠加）

#endif //__BUZZER_H__
