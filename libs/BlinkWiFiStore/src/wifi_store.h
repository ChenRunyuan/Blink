/**
 * @file wifi_store.h
 * @brief WiFi 配置存储（专用存储模块，SSID/密码持久化）
 * @details
 *   本模块把配网得到的 SSID/密码持久保存，下次开机由 wifi 模块读出并自动连接。
 *   存储格式（magic + ssid + pass）由本模块私有定义，具体写到 ESP32 NVS 还是
 *   ESP8266 EEPROM 由 wifi_store_port 适配，通用层不感知。
 *
 *   提供 WifiStore_Save（立即落盘，ssid 为空则拒绝）与 WifiStore_Load（无有效数据返回 false）。
 *   依赖 config.h、wifi_store_port。
 */

#ifndef __WIFI_STORE_H__
#define __WIFI_STORE_H__

#include "blink_config.h"

#define WIFI_STORE_SSID_LEN  33   // SSID 缓冲长度（最长 32 + '\0'）
#define WIFI_STORE_PASS_LEN  65   // 密码缓冲长度（最长 64 + '\0'，空表示开放网络）

bool WifiStore_Save(const char *ssid, const char *pass); // 保存配置（立即落盘），ssid 为空则拒绝
bool WifiStore_Load(char *ssid, char *pass);             // 读取配置；无有效数据返回 false
bool WifiStore_Clear(void);                              // 清除配置（恢复出厂用）；失败返回 false

#endif //__WIFI_STORE_H__
