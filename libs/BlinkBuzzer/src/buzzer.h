/**
 * @file buzzer.h
 * @brief 蜂鸣器模块（面向有源蜂鸣器，单 GPIO 驱动，无需定时器或第三方库）
 * @details
 *   本模块用单个 GPIO 驱动有源蜂鸣器，支持“响 N 声”（按次数、带 响/静 相位切换）。
 *   默认开机静音。
 *
 *   本模块不依赖调度器：buzzer_beep 只登记“要响几声”，相位切换由外部每轮 loop
 *   调用 Buzzer_Tick() 推进；因此可单独复制到任意工程使用。
 *
 *   关键配置（可按接线修改）：蜂鸣器信号脚 BUZZER_PIN、触发电平 BUZZER_ON_LEVEL /
 *   BUZZER_OFF_LEVEL、每声 响/静 时长 BUZZER_ON_MS / BUZZER_OFF_MS。
 */
#ifndef __BUZZER_H__
#define __BUZZER_H__

#include <Arduino.h>

// ============ 新手一般只需要改下面这几行 ============
#ifndef BUZZER_PIN
    #define BUZZER_PIN 19          // 蜂鸣器信号脚接的 GPIO（23 已让给 RIGHT 输出）
#endif

// 触发电平：大部分有源蜂鸣器是“低电平触发”（给 LOW 才响），少数模块是 HIGH 触发。
// 如果接上后“一直响”或“不响”，把 LOW 改成 HIGH 试试即可。
#ifndef BUZZER_ON_LEVEL
    #define BUZZER_ON_LEVEL LOW    // 响 = 这个电平；静音 = 相反电平
#endif
#ifndef BUZZER_OFF_LEVEL
    #define BUZZER_OFF_LEVEL HIGH
#endif

// 每声“响多久 / 静多久”（毫秒）
#define BUZZER_ON_MS   100
#define BUZZER_OFF_MS  100

// ====================================================

void Buzzer_Init(void);              // 引脚初始化（静音），不注册任何任务
void Buzzer_Tick(void);              // 相位推进：由外部每轮 loop 调用

void buzzer_beep(unsigned int freq, unsigned int times); // 响 N times 声（freq 对有源蜂鸣器无意义，随便填）
bool buzzer_is_busy(void);           // 是否有“按次数响”的任务正在播放（配网提示音防叠加）

#endif //__BUZZER_H__
