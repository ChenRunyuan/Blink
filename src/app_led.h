/**
 * @file app_led.h
 * @brief LED 状态策略装配
 * @details LED 驱动只负责“怎么亮”，本模块负责“什么时候亮哪种”：
 *          配网 > WiFi 连接中/失败 > 云端未连 > 全部连通。
 *          同时把 LED 驱动发出的事件（自检开始/完成、手动接管）转成日志。
 */

#ifndef __APP_LED_H__
#define __APP_LED_H__

#include "led.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 绑定状态灯实例并安装事件→日志钩子（必须在 Led_Attach 之前调用） */
void AppLed_AttachEvents(LedHandle *led);

/** @brief LED 状态决策循环任务（由 init.cpp 统一登记，在 Led_Attach 之后运行） */
void AppLed_Task(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_LED_H__ */
