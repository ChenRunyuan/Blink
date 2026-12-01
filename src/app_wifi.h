/**
 * @file app_wifi.h
 * @brief WiFi 提示音策略装配
 * @details 把 WiFi 连接状态映射为蜂鸣器提示：
 *          - 连接成功：响 3 声；
 *          - 未连接且不在连接中：每 3 秒响 1 声。
 *          wifi_manager 本身不依赖 buzzer，策略统一放在应用层。
 */

#ifndef __APP_WIFI_H__
#define __APP_WIFI_H__

#include "buzzer.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 绑定提示音用的蜂鸣器实例并注册连接钩子（不注册任务） */
void AppWifiPolicy_Init(BuzzerHandle *buzzer);

/** @brief WiFi 状态提示音循环任务：未连接时每 3 秒提示一次 */
void AppWifi_Task(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_WIFI_H__ */
