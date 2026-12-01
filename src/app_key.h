/**
 * @file app_key.h
 * @brief 按键应用行为装配
 * @details 把 key 模块产生的“按下/短按/长按/双击”事件，绑定到 LED、蜂鸣器、
 *          点灯 App 和 WiFi 配网等具体业务。key 模块本身不依赖这些业务模块。
 */

#ifndef __APP_KEY_H__
#define __APP_KEY_H__

#include "key.h"
#include "led.h"
#include "buzzer.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 注册 BOOT 按键事件回调（key=按键实例，led=状态灯实例，buzzer=提示音实例） */
void AppKey_Init(KeyHandle *key, LedHandle *led, BuzzerHandle *buzzer);

#ifdef __cplusplus
}
#endif

#endif /* __APP_KEY_H__ */
