/**
 * @file wifi_store_port.cpp
 * @brief WiFi 配置存储的平台适配实现
 * @details
 *   - ESP32：使用 Preferences（NVS）
 *   - ESP8266：使用 EEPROM
 *   其他平台在编译期直接报错，避免“能编译但存不进去”。
 */

#include "wifi_store_port.h"

#if defined(ESP32)

#include <Preferences.h>

#define WIFI_STORE_PORT_NS  "wifi_cfg"
#define WIFI_STORE_PORT_KEY "cfg"

bool WifiStorePort_Read(void *buf, size_t len)
{
    if (buf == NULL || len == 0) return false;

    Preferences prefs;
    if (!prefs.begin(WIFI_STORE_PORT_NS, true))
    {
        return false;
    }

    size_t storedLen = prefs.getBytesLength(WIFI_STORE_PORT_KEY);
    if (storedLen != len)
    {
        prefs.end();
        return false;
    }

    size_t n = prefs.getBytes(WIFI_STORE_PORT_KEY, buf, len);
    prefs.end();
    return n == len;
}

bool WifiStorePort_Write(const void *buf, size_t len)
{
    if (buf == NULL || len == 0) return false;

    Preferences prefs;
    if (!prefs.begin(WIFI_STORE_PORT_NS, false))
    {
        return false;
    }

    size_t n = prefs.putBytes(WIFI_STORE_PORT_KEY, buf, len);
    prefs.end();
    return n == len;
}

#elif defined(ESP8266)

#include <EEPROM.h>

bool WifiStorePort_Read(void *buf, size_t len)
{
    if (buf == NULL || len == 0) return false;

    if (!EEPROM.begin(len))
    {
        return false;
    }

    uint8_t *p = (uint8_t *)buf;
    for (size_t i = 0; i < len; ++i)
    {
        p[i] = EEPROM.read(i);
    }
    return true;
}

bool WifiStorePort_Write(const void *buf, size_t len)
{
    if (buf == NULL || len == 0) return false;

    if (!EEPROM.begin(len))
    {
        return false;
    }

    const uint8_t *p = (const uint8_t *)buf;
    for (size_t i = 0; i < len; ++i)
    {
        EEPROM.write(i, p[i]);
    }
    return EEPROM.commit();
}

#else
#error "wifi_store_port: only ESP32 / ESP8266 are supported"
#endif
