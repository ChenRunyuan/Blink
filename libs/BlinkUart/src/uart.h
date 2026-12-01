/**
 * @file uart.h
 * @brief 串口数据接收模块（多实例句柄版，只负责逐行收取文本）
 * @details
 *   每个串口对应一个 UartHandle（可静态定义，无堆分配），可分别绑定
 *   Serial / Serial1 / Serial2：
 *
 *     static UartHandle s_uart1;
 *     void setup() {
 *         UART_Attach(&s_uart1, &Serial1, 115200);
 *         UART_SetLineHandler(&s_uart1, onLine);
 *     }
 *     void loop() { UART_Tick(&s_uart1); }
 *
 *   本模块只做“串口字节 → 一行文本”，不解析命令、不依赖 cmd；
 *   收到完整一行时调用外部注入的行处理函数（本工程注入 Cmd_Dispatch）。
 */
#ifndef __UART_H__
#define __UART_H__

#include <Arduino.h>

/** @brief 收到完整一行时的回调（行尾不含 '\r'/'\n'） */
typedef void (*UartLineHandler)(const char *line);

/**
 * @brief 单个串口实例的配置与接收状态
 * @note 由调用方静态定义并传给 UART_Attach；不要手工修改字段。
 */
typedef struct UartHandle {
    HardwareSerial  *serial;                    // 绑定的串口对象
    char             buf[128];                  // 单行接收缓冲
    uint8_t          idx;                       // 当前写入位置
    UartLineHandler  line_handler;              // 行处理回调
} UartHandle;

/**
 * @brief 绑定串口实例并初始化波特率（不注册任何任务）
 * @param uart 串口实例
 * @param serial 串口对象（&Serial / &Serial1 / &Serial2 等）
 * @param baudRate 波特率
 */
void UART_Attach(UartHandle *uart, HardwareSerial *serial, uint32_t baudRate);
void UART_SetLineHandler(UartHandle *uart, UartLineHandler handler); // NULL=只收不处理
void UART_Tick(UartHandle *uart);            // 串口轮询：由外部每轮 loop 调用

#endif  // __UART_H__
