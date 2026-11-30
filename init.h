
/**
 * @file init.h
 * @brief 初始化框架头文件（userInit 声明）
 * @details
 *   本头文件声明 init.cpp 对外提供的接口：用户初始化入口 userInit。
 *   主循环回调表的注册/注销与类型定义见 loop_sched.h。
 *   由 Blink.ino 的 setup 间接调用。
 */

#ifndef __INIT_H__
#define __INIT_H__

void userInit(void);

#endif 
