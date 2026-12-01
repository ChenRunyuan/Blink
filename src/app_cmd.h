/**
 * @file app_cmd.h
 * @brief 应用层串口指令装配
 * @details cmd 模块只负责解析和分发；具体命令含义放在 app_cmd 中。
 *          uart/cmd 保持与业务无关，ESP8266/ESP32 都能复用。
 */

#ifndef __APP_CMD_H__
#define __APP_CMD_H__

#include "led.h"
#include "buzzer.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 注册本工程的串口调试指令（led=状态灯实例，buzzer=蜂鸣器实例） */
void AppCmd_Init(LedHandle *led, BuzzerHandle *buzzer);

#ifdef __cplusplus
}
#endif

#endif /* __APP_CMD_H__ */
