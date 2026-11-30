/**
 * @file Blink.ino
 * @brief Arduino 主程序入口（setup/loop）
 * @details
 *   主循环调度器已抽成独立库 BlinkLoopSched：
 *     - 声明见 loop_sched.h：mainInit / registerLoopCallBack /
 *       unRegisterLoopCallBack / loopSchedRun；
 *     - 值班表容量由 LOOP_FUNC_SIZE 控制（默认 16，可在编译选项覆盖）。
 *   各硬件模块（led/key/buzzer/uart/wifi）只提供 Init + Tick，不自行注册任务；
 *   应用策略任务（app_led/app_wifi/blinker）同样只提供任务函数；
 *   所有任务统一由 src/init.cpp 的 userInit() 装配并登记到主循环调度器。
 *
 *   使用约定：
 *     1) setup() 先 mainInit() 清空值班表，再 userInit() 注册任务；
 *     2) loop() 调用 loopSchedRun()，按格子编号依次执行所有任务；
 *     3) 任务必须短小、非阻塞，需要定时请自行用 millis() 判断。
 */

#include <Arduino.h>

#include "src/init.h"

/*
 * 工程依赖的本地库：在这里显式包含，保证 Arduino IDE 的依赖发现阶段
 * 能找到并编译它们（仅写在 .cpp 里的 include 不一定会被扫描到）。
 */
#include <blink_config.h>
#include <Log.h>
#include <loop_sched.h>
#include <uart.h>
#include <cmd.h>
#include <led.h>
#include <key.h>
#include <buzzer.h>
#include <time_fmt.h>
#include <wifi_manager.h>
#include <wifi_store.h>

void setup() {
    mainInit();           // 先清空值班表
    userInit();           // 再初始化各模块并注册任务
}

void loop() {
    loopSchedRun();       // 执行一轮任务表（内部最后会 yield()）
}
