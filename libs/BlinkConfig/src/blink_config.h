/**
 * @file blink_config.h
 * @brief Blink 模块公共基础头文件（Arduino/标准库）
 * @details
 *   只放“几乎所有模块都需要的公共基础”：Arduino.h 和常用标准库。
 *   日志请显式包含 Log.h；主循环调度请显式包含 loop_sched.h，
 *   避免所有模块被日志/调度器间接绑死。
 *
 *   注意：文件名刻意不叫 config.h。ESP-IDF 自带的
 *   bt/common/osi/include/osi/config.h 也使用 __CONFIG_H__ 作为包含卫士，
 *   同名文件会让本头文件被跳过（表现为 size_t/NULL/Serial 未定义），
 *   因此改名为 blink_config.h，包含卫士也同步改成 __BLINK_CONFIG_H__。
 */

#ifndef __BLINK_CONFIG_H__
#define __BLINK_CONFIG_H__

#include <Arduino.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdarg.h>                // 可变参数
#include <stdlib.h>                // atoi 等

#endif //__BLINK_CONFIG_H__
