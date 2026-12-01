/**
 * @file blinker_app.h
 * @brief 点灯科技（Blinker）云接入模块（WiFi 接入方式）
 * @details
 *   本模块把设备接入点灯科技服务器：使用官方 Blinker 库（BLINKER_WIFI），
 *   复用配网模块已保存的 WiFi 凭据，在 WiFi 连上后再启动 Blinker，
 *   避免与现有 AP 配网争抢 WiFi 控制权。
 *
 *   App 功能（组件数据键名见下方宏，必须与点灯 App 里设置的“数据键名”一致）：
 *     - btn-led     ：开关板载 LED（on/off，按下发送 tap 时按当前状态翻转）
 *     - btn-buzzer  ：蜂鸣器响一声
 *     - 按键事件     ：物理按键的短按/长按/双击经 Blinker.notify 上报
 *
 *   由 init.cpp 调用 BlinkerApp_Init 并登记 BlinkerApp_Task；
 *   主流程不依赖 FreeRTOS；ESP32 的本地模式定时重连使用一次性后台任务，避免阻塞本地业务。
 *   依赖 config.h。
 */
#ifndef __BLINKER_APP_H__
#define __BLINKER_APP_H__

#include <blink_config.h>

/* ==================== 点灯科技参数 ==================== */
// Secret Key 放在不进版本库的 secrets.h 中，避免随源码泄露。
// 点灯 App -> 添加设备 -> Arduino -> WiFi 接入 -> Secret Key
#include "../secrets.h"

#ifndef BLINKER_AUTH_KEY
#error "请创建 secrets.h 并定义 BLINKER_AUTH_KEY（该文件不应提交到版本库）"
#endif

// App 组件“数据键名”：必须与点灯 App 编辑界面里填的完全一致
#ifndef BLINKER_LED_WIDGET
#define BLINKER_LED_WIDGET     "btn-led"
#endif
#ifndef BLINKER_BUZZER_WIDGET
#define BLINKER_BUZZER_WIDGET  "btn-buzzer"
#endif

/* ==================== 接口 ==================== */

/** 初始化点灯云接入（不注册任务；任务由 init.cpp 统一登记） */
void BlinkerApp_Init(void);

/** 点灯云主循环任务：WiFi 连上后自动启动 Blinker 并处理云端消息 */
void BlinkerApp_Task(void);

/** 是否已成功启动 Blinker（已调用 begin，不代表云端已握手） */
bool BlinkerApp_IsReady(void);

/** 云端是否已真正连接（已 begin 且底层 MQTT 连接成功） */
bool BlinkerApp_IsConnected(void);

/** 是否处于本地独立模式（连续云端连接失败后降级，定时后台重连） */
bool BlinkerApp_IsLocalMode(void);

/** 上报物理按键事件（如 "短按" / "长按" / "双击"），未启动时静默忽略 */
void BlinkerApp_NotifyKeyEvent(const char *evt);

/** 同步 LED 开关状态到 App 的 btn-led 组件（物理按键控制 LED 后调用） */
void BlinkerApp_NotifyLedState(bool on);

#endif //__BLINKER_APP_H__
