/**
 * @file wifi_manager.h
 * @brief WiFi 配网模块（STA 自动连接 + AP 强制门户配网，移植自 ESP_MCP23017）
 * @details
 *   本模块负责 WiFi 接入：Wifi_Init 在启动时调用，读取最多 5 组已保存网络，
 *   扫描后优先连接信号最强的一组，无保存记录则自动进入配网模式；
 *   Wifi_StartConfigMode 可手动进入配网模式。
 *
 *   配网流程：设备开放热点 ESP_XXXXXX（开放热点，无密码）->
 *   手机连上后浏览器经 DNS 劫持+重定向
 *   自动弹出配网页（http://192.168.4.1）-> 扫描并选择 WiFi、输入密码、保存并重启 -> 配置写入 NVS，
 *   重启后自动连接。
 *
 *   ==== 解耦约定 ====
 *   本库不依赖任何调度器：连接超时检查、DNS/网页处理、失联自愈看门狗都由
 *   Wifi_Tick() 在一轮调用内完成，外部每轮 loop 调用一次即可。
 *   提示音/指示灯等状态反馈策略不在本模块内，由应用层经 Wifi_RegConnectHook 等接口注入。
 *   依赖 blink_config.h、BlinkLog、BlinkWiFiStore、WiFi/WebServer/DNSServer。
 */
#ifndef __WIFI_MANAGER_H__
#define __WIFI_MANAGER_H__

#include "blink_config.h"

#define WIFI_CONNECT_TIMEOUT_MS 15000   // STA 连接超时(ms)

// 长时间失联自愈：连续失联超过此时长(ms)自动重启（默认 10 分钟）。
// 掉线先由 SDK setAutoReconnect 自动重连，仍失联则重启走一遍连接流程，避免设备永久掉线。
#ifndef WIFI_LOST_REBOOT_MS
#define WIFI_LOST_REBOOT_MS  (10 * 60 * 1000)
#endif

// 配网模式最长持续时间：超时自动重启，避免设备永久停在 AP 模式。
#ifndef WIFI_CONFIG_TIMEOUT_MS
#define WIFI_CONFIG_TIMEOUT_MS (10 * 60 * 1000)
#endif

void Wifi_Init(void);            // 读取最多 5 组已保存网络，扫描后连接信号最强的一组；无记录则进入配网模式
void Wifi_Tick(void);            // 后台推进：连接超时、配网网页/DNS、失联自愈（每轮 loop 调用）
void Wifi_StartConfigMode(void); // 进入 AP 配网模式（开热点 + DNS 劫持 + 配网网页）
bool wifi_is_connected(void);    // STA 当前是否已连上 WiFi
bool Wifi_IsConnecting(void);    // 是否正在后台连接 WiFi（开机握手阶段）
bool Wifi_IsConfigMode(void);    // 是否处于 AP 配网模式（上层据此暂停云端任务，避免切回 STA）
void Wifi_RegConnectHook(void (*fn)(void)); // 注册"STA 刚连上成功"钩子（一次性触发；传 NULL 清除）
const char *Wifi_GetSsid(void);      // 当前选中的 SSID（无配置返回空串）
const char *Wifi_GetPassword(void);  // 已配置的密码（无配置返回空串）

#endif //__WIFI_MANAGER_H__
