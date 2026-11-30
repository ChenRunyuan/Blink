/**
 * @file uart.cpp
 * @brief 串口数据接收模块实现
 * @details
 *   本模块只做“串口字节 → 一行文本”：初始化串口、逐字节缓存、遇到换行就
 *   把这一行交给外部注入的行处理函数（本工程注入 Cmd_Dispatch）。
 *   命令怎么解析、有哪些命令，都不在本模块关心范围内。
 *   不依赖调度器，由外部每轮 loop 调用 UART_Tick。
 */

#include "uart.h"

#include <string.h>

/* ==================== 静态变量 ==================== */
static char s_serial_buf[128] = {0};      /* 串口接收缓冲区（一行） */
static uint8_t s_serial_idx = 0;          /* 串口接收索引 */
static UartLineHandler s_line_handler = NULL; /* 行处理回调（由外部注入） */

/**
 * @brief 初始化串口
 * @param baud_rate 串口波特率
 * @note 只做硬件初始化；轮询由外部调用 UART_Tick 驱动。
 */
void UART_Init(uint32_t baud_rate) {
    Serial.begin(baud_rate);
}

/**
 * @brief 注入行处理函数
 * @param handler 收到完整一行时调用；传 NULL 表示只接收不处理
 */
void UART_SetLineHandler(UartLineHandler handler) {
    s_line_handler = handler;
}

/* ==================== 串口输入处理 ==================== */
/**
 * @brief 串口轮询：缓存完整一行后交给外部行处理函数
 * @details 收到 '\n'/'\r' 即把缓冲的一行交给处理函数。
 *          本函数不解析命令，也不依赖 cmd 模块。
 */
void UART_Tick(void) {
    // 单次最多处理 128 字节：如果串口数据持续不断，避免 while 一直占着主循环，
    // 剩下的数据留到下一轮 loop() 继续处理，按键/LED 等任务仍能及时执行。
    int budget = 128;
    while (budget-- > 0 && Serial.available()) {
        char c = Serial.read();

        if (c == '\n' || c == '\r') {
            if (s_serial_idx > 0) {
                s_serial_buf[s_serial_idx] = '\0';

                if (s_line_handler != NULL) {
                    s_line_handler(s_serial_buf);   // 解析与分发交给外部
                }
                s_serial_idx = 0;
                memset(s_serial_buf, 0, sizeof(s_serial_buf));
            }
        } else if (s_serial_idx < sizeof(s_serial_buf) - 1) {
            s_serial_buf[s_serial_idx++] = c;
        }
    }
}
