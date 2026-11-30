/**
 * @file key.h
 * @brief 按键模块（BOOT0/FLASH 按键，GPIO0/D3，低电平有效，支持短按/长按/双击/按下即时事件）
 * @details
 *   本模块驱动一个机械按键，把按键动作归纳为四种事件：
 *   按下即时（消抖确认按下的瞬间，用于即时反馈）、短按（按下松开、并等 KEY_DOUBLE_MS 确认无第二下）、
 *   长按（按住达 KEY_LONG_MS 触发一次）、双击（KEY_DOUBLE_MS 内第二下按下松开）。
 *
 *   本模块不含任何默认业务行为（不依赖 LED/蜂鸣器/调度器）：
 *     - 事件处理全部由外部通过 Key_RegEvent 注册；
 *     - 按键扫描由外部每轮 loop 调用 Key_Tick() 驱动。
 *   因此本库可以单独复制到任意工程，不依赖本工程的任何其他库。
 */
#ifndef __KEY_H__
#define __KEY_H__

#include <Arduino.h>

#ifndef KEY_PIN
    #define KEY_PIN 0              // BOOT0(FLASH) 按键接 GPIO0，按下接 GND
#endif

// 按键事件类型
#define KEY_EVENT_SHORT   0        // 短按
#define KEY_EVENT_LONG    1        // 长按
#define KEY_EVENT_DOUBLE  2        // 双击
#define KEY_EVENT_PRESS   3        // 按下即时（消抖确认按下的瞬间，用于即时反馈）
#define KEY_EVENT_MAX     4

typedef void (*KeyEventHandler)(void);

void Key_Init(void);               // 引脚初始化（不注册任何任务）
void Key_Tick(void);               // 按键扫描：由外部每轮 loop 调用
void Key_RegEvent(uint8_t event, KeyEventHandler handler); // 注册指定事件的处理函数（NULL=清除）

#endif //__KEY_H__
