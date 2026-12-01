/**
 * @file wifi_store.h
 * @brief WiFi 配置存储（最多 5 组 SSID/密码持久化）
 * @details
 *   本模块把配网得到的多组 SSID/密码持久保存，下次开机由 wifi 模块扫描并选择
 *   信号最强的一组自动连接。存储格式由本模块私有定义，具体写到 ESP32 NVS 还是
 *   ESP8266 EEPROM 由 wifi_store_port 适配，通用层不感知。
 *
 *   兼容旧版单网络配置：首次读取旧格式时会自动转换为多网络格式。
 *   依赖 config.h、wifi_store_port。
 */

#ifndef __WIFI_STORE_H__
#define __WIFI_STORE_H__

#include "blink_config.h"

#define WIFI_STORE_SSID_LEN  33   // SSID 缓冲长度（最长 32 + '\0'）
#define WIFI_STORE_PASS_LEN  65   // 密码缓冲长度（最长 64 + '\0'，空表示开放网络）

#ifndef WIFI_STORE_MAX_APS
#define WIFI_STORE_MAX_APS   5    // 最多保存的 WiFi 数量
#endif

/** 一组 WiFi 凭据 */
typedef struct {
    char ssid[WIFI_STORE_SSID_LEN];
    char pass[WIFI_STORE_PASS_LEN];
} WifiStoreAp_t;

bool WifiStore_Add(const char *ssid, const char *pass);   // 新增或更新一组凭据；已满且不是更新时返回 false
bool WifiStore_Remove(const char *ssid);                  // 删除指定 SSID；不存在返回 false
uint8_t WifiStore_List(WifiStoreAp_t *out, uint8_t max);  // 读取全部凭据，返回实际数量
uint8_t WifiStore_Count(void);                            // 已保存的凭据数量
bool WifiStore_Clear(void);                               // 清除全部配置；失败返回 false

#endif //__WIFI_STORE_H__
