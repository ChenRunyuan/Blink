/**
 * @file Log.cpp
 * @brief 统一格式化输出实现（绕开 Print::printf 的短输出分支）
 * @details
 *   背景：ESP32 Arduino core 2.0.9 的 Print::printf（cores/esp32/Print.cpp）
 *   在格式化结果短于 64 字节时，使用栈上的 char loc_buf[64] 缓冲；
 *   实测该分支在本工程运行期(run-time)无任何输出，而长于 64 字节、
 *   改走 malloc 的那条分支正常（开机日志 "[out] 输出控制已初始化..."
 *   约 114 字节，即由 malloc 分支输出，可正常看到）。
 *   表现：所有短 printf（help 的指令行、[out] 指令日志、[TM1638] 打印）
 *   全部静默丢失，而 Serial.print/println 一直正常。
 *
 *   解决办法：不调用 Print::printf，自己 vsnprintf 到静态缓冲后
 *   直接 Serial.write()，最终与 Serial.print/println 走同一条
 *   HardwareSerial::write -> uartWriteBuf 路径。
 *
 *   本函数由 Log.h 的 LOG_I/LOG_W/LOG_E/LOG_BARE 宏调用，
 *   也是各模块直接做格式化输出的统一入口（uart.cpp、tm1638_reader.cpp）。
 *   注意：使用静态缓冲，非可重入，只应在 setup/loop 上下文调用，不可用于 ISR。
 */

#include "Log.h"

#include <stdarg.h>
#include <stdio.h>

/**
 * @brief printf 风格的串口输出（不经过 Print::printf）
 * @param fmt 格式串（printf 风格，支持 %s/%d/%u/%x/%c/%% 等）
 * @return 实际写出的字节数；fmt 为空或格式化失败返回 0
 * @author cry
 * @date 2026-09-13
 * @version 1.0
 */
size_t Log_Printf(const char *fmt, ...)
{
    static char s_buf[256];     /* 静态缓冲：不占调用者栈，也避开 core 的 64 字节分支 */

    if (fmt == NULL) return 0;

    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(s_buf, sizeof(s_buf), fmt, ap);
    va_end(ap);

    if (n <= 0) return 0;                                  /* 格式化失败 */
    if (n > (int)sizeof(s_buf) - 1) n = (int)sizeof(s_buf) - 1;  /* 超长截断 */

    return Serial.write((const uint8_t *)s_buf, (size_t)n);
}
