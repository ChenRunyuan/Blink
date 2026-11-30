/**
 * @file app_cmd.h
 * @brief 应用层串口指令装配
 * @details cmd 模块只负责解析和分发；具体命令含义放在 app_cmd 中。
 *          uart/cmd 保持与业务无关，ESP8266/ESP32 都能复用。
 */

#ifndef __APP_CMD_H__
#define __APP_CMD_H__

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 注册本工程的串口调试指令（在 userInit 末尾调用） */
void AppCmd_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_CMD_H__ */
