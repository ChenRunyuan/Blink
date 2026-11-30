/**
 * @file wifi_store.cpp
 * @brief WiFi 配置存储实现（SSID/密码持久化到 NVS）
 * @details
 *   实现 wifi_store.h 的接口：把配网得到的 SSID/密码按私有格式（magic + ssid + pass）保存，
 *   提供保存（ssid 为空则拒绝）与读取（无有效数据返回 false）。
 *   具体存储介质由 wifi_store_port 适配：ESP32 用 NVS，ESP8266 用 EEPROM。
 *   依赖 wifi_store.h、wifi_store_port、log。
 */

#include "wifi_store.h"
#include "wifi_store_port.h"
#include "Log.h"

#define WIFI_STORE_MAGIC  0xA5C35A3C   // 配置有效标志（防止空片 0xFF 误判）

// 本区私有数据格式（整块二进制存入 NVS）
typedef struct {
    uint32_t magic;                    // = WIFI_STORE_MAGIC 才认为配置有效
    char ssid[WIFI_STORE_SSID_LEN];    // WiFi 名
    char pass[WIFI_STORE_PASS_LEN];    // WiFi 密码（空表示开放网络）
} wifi_cfg_t;

/**
 * @brief 保存 WiFi 配置（立即落盘），ssid 为空则拒绝
 * @param ssid 待保存的 WiFi 名称
 * @param pass 待保存的 WiFi 密码
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 * @return 保存成功返回 true，失败返回 false
 */
bool WifiStore_Save(const char *ssid, const char *pass)
{
    if (ssid == NULL || ssid[0] == '\0') return false;
    // 超长直接拒绝，避免静默截断后保存了错误的凭据
    if (strlen(ssid) >= WIFI_STORE_SSID_LEN) return false;
    if (pass != NULL && strlen(pass) >= WIFI_STORE_PASS_LEN) return false;

    wifi_cfg_t cfg;
    cfg.magic = WIFI_STORE_MAGIC;
    memset(cfg.ssid, 0, sizeof(cfg.ssid));
    memset(cfg.pass, 0, sizeof(cfg.pass));
    strncpy(cfg.ssid, ssid, sizeof(cfg.ssid) - 1);
    if (pass != NULL) strncpy(cfg.pass, pass, sizeof(cfg.pass) - 1);

    if (!WifiStorePort_Write(&cfg, sizeof(cfg)))
    {
        LOG_E("WiFi 配置保存失败：平台存储写入失败");
        return false;
    }
    return true;
}

/**
 * @brief 读取已保存的 WiFi 配置
 * @param ssid 用于存放读出的 WiFi 名称的缓冲区
 * @param pass 用于存放读出的 WiFi 密码的缓冲区
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 * @return 读取到有效配置返回 true，否则返回 false
 */
bool WifiStore_Load(char *ssid, char *pass)
{
    if (ssid == NULL || pass == NULL) return false;

    wifi_cfg_t cfg;
    if (!WifiStorePort_Read(&cfg, sizeof(cfg)))
    {
        return false;
    }
    if (cfg.magic != WIFI_STORE_MAGIC) return false;
    cfg.ssid[WIFI_STORE_SSID_LEN - 1] = '\0';
    cfg.pass[WIFI_STORE_PASS_LEN - 1] = '\0';
    if (cfg.ssid[0] == '\0') return false;

    memcpy(ssid, cfg.ssid, WIFI_STORE_SSID_LEN);
    memcpy(pass, cfg.pass, WIFI_STORE_PASS_LEN);
    return true;
}

/**
 * @brief 清除已保存的 WiFi 配置（写入无效 magic），下次开机将进入配网模式
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
bool WifiStore_Clear(void)
{
    wifi_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));        // magic=0 ≠ WIFI_STORE_MAGIC，判定为无配置

    if (!WifiStorePort_Write(&cfg, sizeof(cfg)))
    {
        LOG_E("WiFi 配置清除失败：平台存储写入失败");
        return false;
    }

    LOG_I("WiFi 配置已清除，下次开机进入配网模式");
    return true;
}
