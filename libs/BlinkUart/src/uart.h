/**
 * @file uart.h
 * @brief 串口数据接收模块头文件
 * @details
 *   只负责串口初始化与逐行收取数据：
 *     UART_Tick 从 Serial 读取字节并缓存成一整行，遇到换行时调用外部注入的
 *     行处理函数（例如 Cmd_Dispatch）。
 *   本模块不依赖 cmd，也不知道命令怎么解析；可单独复制到任意工程。
 */

#ifndef __UART_H__
#define __UART_H__

#include <Arduino.h>

/** @brief 收到完整一行时的回调（行尾不含 '\r'/'\n'） */
typedef void (*UartLineHandler)(const char *line);

void UART_Init(uint32_t baud_rate);               // 初始化串口（不注册任何任务）
void UART_SetLineHandler(UartLineHandler handler); // 注入行处理函数（NULL=只收不发）
void UART_Tick(void);                             // 串口轮询：由外部每轮 loop 调用

#endif  // __UART_H__
