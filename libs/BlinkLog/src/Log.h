/**
 * @file Log.h
 * @brief 日志系统（分级 INFO/WARN/ERROR，printf 风格宏，颜色可开关）
 * @details
 *   本头文件提供分级日志输出：按 CURRENT_LOG_LEVEL 控制 INFO/WARN/ERROR 三级日志的编译与输出，
 *   使用 printf 风格格式串（无需再传 tag）。
 *   颜色由 LOG_USE_COLOR 控制：默认 0=纯文本，设为 1 时输出 ANSI 颜色。
 *   另提供无换行的 LOG_BARE。
 *
 *   所有日志宏均基于 Log_Printf（自建静态缓冲 + Serial.write，不用 Print::printf）；
 *   通过修改 CURRENT_LOG_LEVEL（默认 LOG_LEVEL_INFO）即可控制输出。
 *   被全工程各模块包含，作为统一的日志入口。
 */

#ifndef LOG_H
#define LOG_H

#include <Arduino.h>

/* 日志级别 */
#define LOG_LEVEL_NONE  0
#define LOG_LEVEL_ERROR 1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_INFO  3

/* 当前日志级别 - 可以通过修改此宏来控制输出 */
#ifndef CURRENT_LOG_LEVEL
#define CURRENT_LOG_LEVEL LOG_LEVEL_INFO
#endif

/* 颜色开关：默认关闭，避免串口工具出现 [0m[32m 乱码；需要颜色时改为 1 */
#ifndef LOG_USE_COLOR
#define LOG_USE_COLOR 0
#endif

#if LOG_USE_COLOR
#define COLOR_RED    "\033[31m"
#define COLOR_YELLOW "\033[33m"
#define COLOR_GREEN  "\033[32m"
#define COLOR_BLUE   "\033[34m"
#define COLOR_RESET  "\033[0m"
#else
#define COLOR_RED    ""
#define COLOR_YELLOW ""
#define COLOR_GREEN  ""
#define COLOR_BLUE   ""
#define COLOR_RESET  ""
#endif

/* ==================== 统一格式化输出入口 ==================== */
/**
 * 不走 Print::printf，改为自建静态缓冲 + Serial.write（实现见 Log.cpp）。
 *
 * 原因：ESP32 Arduino core 2.0.9 的 Print::printf 在结果短于 64 字节时走
 * 栈上的 char loc_buf[64] 分支，实测该分支在本工程运行期完全无输出；
 * 只有长于 64 字节、改走 malloc 的分支正常。于是所有短 printf
 * （help 指令行、[out] 指令日志、[TM1638] 打印）都会静默丢失，
 * 而 Serial.print/println 始终正常。
 * 各模块需要格式化输出时一律走 Log_Printf，不要再直接调用 Serial.printf。
 */
size_t Log_Printf(const char *fmt, ...);

/* 日志宏定义 */
#if CURRENT_LOG_LEVEL >= LOG_LEVEL_INFO
#define LOG_I(fmt, ...) Log_Printf("[%lu] " COLOR_GREEN "[INFO] " fmt "\n" COLOR_RESET, (unsigned long)millis(), ##__VA_ARGS__)
#else
#define LOG_I(fmt, ...)
#endif

#if CURRENT_LOG_LEVEL >= LOG_LEVEL_WARN
#define LOG_W(fmt, ...) Log_Printf("[%lu] " COLOR_YELLOW "[WARN] " fmt "\n" COLOR_RESET, (unsigned long)millis(), ##__VA_ARGS__)
#else
#define LOG_W(fmt, ...)
#endif

#if CURRENT_LOG_LEVEL >= LOG_LEVEL_ERROR
#define LOG_E(fmt, ...) Log_Printf("[%lu] " COLOR_RED "[ERROR] " fmt "\n" COLOR_RESET, (unsigned long)millis(), ##__VA_ARGS__)
#else
#define LOG_E(fmt, ...)
#endif

/* 无换行日志输出（用于进度指示） */
#define LOG_BARE(fmt, ...) Log_Printf(fmt, ##__VA_ARGS__)

#endif /* LOG_H */
