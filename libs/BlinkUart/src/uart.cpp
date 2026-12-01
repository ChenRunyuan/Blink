/**
 * @file uart.cpp
 * @brief 串口数据接收模块实现（多实例句柄版）
 * @details
 *   每个 UartHandle 保存自己的串口对象、接收缓冲与行处理回调，多个串口互不干扰。
 *   本模块只做“串口字节 → 一行文本”：逐字节缓存，遇到换行就把这一行交给
 *   外部注入的行处理函数（本工程注入 Cmd_Dispatch）。
 *   命令怎么解析、有哪些命令，都不在本模块关心范围内。
 *   不依赖调度器，由外部每轮 loop 调用 UART_Tick(&uart)。
 */

#include "uart.h"

#include <string.h>

/**
 * @brief 绑定串口实例并初始化波特率
 * @param uart 串口实例
 * @param serial 串口对象（&Serial / &Serial1 / &Serial2 等）
 * @param baudRate 波特率
 * @note 只做硬件初始化；轮询由外部调用 UART_Tick(&uart) 驱动。
 */
void UART_Attach(UartHandle *uart, HardwareSerial *serial, uint32_t baudRate)
{
    if (uart == NULL || serial == NULL) return;

    memset(uart, 0, sizeof(*uart));
    uart->serial = serial;
    uart->serial->begin(baudRate);
}

/**
 * @brief 注入行处理函数
 * @param handler 收到完整一行时调用；传 NULL 表示只接收不处理
 */
void UART_SetLineHandler(UartHandle *uart, UartLineHandler handler)
{
    if (uart != NULL) uart->line_handler = handler;
}

/**
 * @brief 串口轮询：缓存完整一行后交给外部行处理函数
 * @details 收到 '\n'/'\r' 即把缓冲的一行交给处理函数。
 *          本函数不解析命令，也不依赖 cmd 模块。
 */
void UART_Tick(UartHandle *uart)
{
    if (uart == NULL || uart->serial == NULL) return;

    // 单次最多处理 128 字节：如果串口数据持续不断，避免 while 一直占着主循环，
    // 剩下的数据留到下一轮 loop() 继续处理，按键/LED 等任务仍能及时执行。
    int budget = 128;
    while (budget-- > 0 && uart->serial->available()) {
        char c = (char)uart->serial->read();

        if (c == '\n' || c == '\r') {
            if (uart->idx > 0) {
                uart->buf[uart->idx] = '\0';

                if (uart->line_handler != NULL) {
                    uart->line_handler(uart->buf);   // 解析与分发交给外部
                }
                uart->idx = 0;
                memset(uart->buf, 0, sizeof(uart->buf));
            }
        } else if (uart->idx < sizeof(uart->buf) - 1) {
            uart->buf[uart->idx++] = c;
        }
    }
}
