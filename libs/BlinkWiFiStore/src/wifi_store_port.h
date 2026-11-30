/**
 * @file wifi_store_port.h
 * @brief WiFi 配置存储的平台适配层
 * @details
 *   wifi_store 只关心“magic + ssid + pass”这组数据的读写；
 *   具体写到 ESP32 NVS 还是 ESP8266 EEPROM，由本模块决定。
 *   这样更换平台时只需要改 wifi_store_port.cpp，不动存储格式和业务。
 */

#ifndef __WIFI_STORE_PORT_H__
#define __WIFI_STORE_PORT_H__

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 读取一整块配置数据；长度不匹配或读取失败返回 false */
bool WifiStorePort_Read(void *buf, size_t len);

/** @brief 写入一整块配置数据；长度不匹配或写入失败返回 false */
bool WifiStorePort_Write(const void *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* __WIFI_STORE_PORT_H__ */
