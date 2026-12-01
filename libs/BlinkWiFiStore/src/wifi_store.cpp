/**
 * @file wifi_store.cpp
 * @brief WiFi 配置存储实现（最多 5 组 SSID/密码持久化到 NVS）
 * @details
 *   实现 wifi_store.h 的接口：把多组 SSID/密码按私有格式保存，支持新增/更新、
 *   删除、枚举与清空。旧版单网络格式会被自动识别并转换为多网络格式。
 *   具体存储介质由 wifi_store_port 适配：ESP32 用 NVS，ESP8266 用 EEPROM。
 *   依赖 wifi_store.h、wifi_store_port、log。
 */

#include "wifi_store.h"
#include "wifi_store_port.h"
#include "Log.h"

#define WIFI_STORE_MAGIC     0xA5C35A3D   // 多网络配置有效标志
#define WIFI_STORE_MAGIC_V1  0xA5C35A3C   // 旧版单网络配置有效标志

// 多网络配置（整块二进制存入 NVS）
typedef struct {
    uint32_t magic;
    uint8_t  count;
    uint8_t  reserved[3];
    WifiStoreAp_t aps[WIFI_STORE_MAX_APS];
} wifi_store_data_t;

// 旧版单网络配置，仅用于兼容读取；sizeof 必须与旧固件写入长度一致
typedef struct {
    uint32_t magic;
    char ssid[WIFI_STORE_SSID_LEN];
    char pass[WIFI_STORE_PASS_LEN];
} wifi_cfg_v1_t;

// 旧固件按 sizeof(wifi_cfg_v1_t) 写入，布局变化会导致无法读取旧配置
static_assert(sizeof(wifi_cfg_v1_t) == 104, "旧版 WiFi 配置结构布局已变化");

/**
 * @brief 读取并规范化配置；无有效数据返回 false
 */
static bool wifi_store_load(wifi_store_data_t *data)
{
    memset(data, 0, sizeof(*data));

    if (WifiStorePort_Read(data, sizeof(*data)) && data->magic == WIFI_STORE_MAGIC)
    {
        if (data->count > WIFI_STORE_MAX_APS) data->count = WIFI_STORE_MAX_APS;

        // 强制字符串结尾并压缩空条目，避免损坏数据导致越界读取
        uint8_t valid = 0;
        for (uint8_t i = 0; i < data->count; ++i)
        {
            data->aps[i].ssid[WIFI_STORE_SSID_LEN - 1] = '\0';
            data->aps[i].pass[WIFI_STORE_PASS_LEN - 1] = '\0';
            if (data->aps[i].ssid[0] == '\0') continue;
            if (valid != i) data->aps[valid] = data->aps[i];
            ++valid;
        }
        data->count = valid;
        return true;
    }

    // 兼容旧版单网络配置：转换为一条记录
    wifi_cfg_v1_t old;
    memset(&old, 0, sizeof(old));
    if (WifiStorePort_Read(&old, sizeof(old)) && old.magic == WIFI_STORE_MAGIC_V1)
    {
        old.ssid[WIFI_STORE_SSID_LEN - 1] = '\0';
        old.pass[WIFI_STORE_PASS_LEN - 1] = '\0';
        if (old.ssid[0] == '\0') return false;

        data->magic = WIFI_STORE_MAGIC;
        data->count = 1;
        strncpy(data->aps[0].ssid, old.ssid, WIFI_STORE_SSID_LEN - 1);
        strncpy(data->aps[0].pass, old.pass, WIFI_STORE_PASS_LEN - 1);
        return true;
    }

    return false;
}

/**
 * @brief 把配置整块写入存储
 */
static bool wifi_store_save(const wifi_store_data_t *data)
{
    if (!WifiStorePort_Write(data, sizeof(*data)))
    {
        LOG_E("WiFi 配置保存失败：平台存储写入失败");
        return false;
    }
    return true;
}

/**
 * @brief 新增或更新一组 WiFi 凭据
 */
bool WifiStore_Add(const char *ssid, const char *pass)
{
    if (ssid == NULL || ssid[0] == '\0') return false;
    if (strlen(ssid) >= WIFI_STORE_SSID_LEN) return false;
    if (pass != NULL && strlen(pass) >= WIFI_STORE_PASS_LEN) return false;

    wifi_store_data_t data;
    if (!wifi_store_load(&data))
    {
        memset(&data, 0, sizeof(data));
        data.magic = WIFI_STORE_MAGIC;
    }

    // 已存在则更新密码，避免重复占用名额
    for (uint8_t i = 0; i < data.count; ++i)
    {
        if (strcmp(data.aps[i].ssid, ssid) == 0)
        {
            memset(data.aps[i].pass, 0, sizeof(data.aps[i].pass));
            if (pass != NULL) strncpy(data.aps[i].pass, pass, sizeof(data.aps[i].pass) - 1);
            return wifi_store_save(&data);
        }
    }

    if (data.count >= WIFI_STORE_MAX_APS)
    {
        LOG_W("WiFi 配置已满（最多 %u 个），请先删除一个", (unsigned)WIFI_STORE_MAX_APS);
        return false;
    }

    uint8_t idx = data.count++;
    memset(&data.aps[idx], 0, sizeof(data.aps[idx]));
    strncpy(data.aps[idx].ssid, ssid, sizeof(data.aps[idx].ssid) - 1);
    if (pass != NULL) strncpy(data.aps[idx].pass, pass, sizeof(data.aps[idx].pass) - 1);

    return wifi_store_save(&data);
}

/**
 * @brief 删除指定 SSID 的凭据
 */
bool WifiStore_Remove(const char *ssid)
{
    if (ssid == NULL || ssid[0] == '\0') return false;

    wifi_store_data_t data;
    if (!wifi_store_load(&data)) return false;

    for (uint8_t i = 0; i < data.count; ++i)
    {
        if (strcmp(data.aps[i].ssid, ssid) != 0) continue;

        for (uint8_t j = i; j + 1 < data.count; ++j)
        {
            data.aps[j] = data.aps[j + 1];
        }
        --data.count;
        memset(&data.aps[data.count], 0, sizeof(data.aps[data.count]));
        return wifi_store_save(&data);
    }

    return false;
}

/**
 * @brief 读取全部凭据
 * @return 实际读取到的数量（不超过 max）
 */
uint8_t WifiStore_List(WifiStoreAp_t *out, uint8_t max)
{
    if (out == NULL || max == 0) return 0;

    wifi_store_data_t data;
    if (!wifi_store_load(&data)) return 0;

    uint8_t n = (data.count < max) ? data.count : max;
    for (uint8_t i = 0; i < n; ++i)
    {
        out[i] = data.aps[i];
    }
    return n;
}

/**
 * @brief 查询已保存的凭据数量
 */
uint8_t WifiStore_Count(void)
{
    wifi_store_data_t data;
    if (!wifi_store_load(&data)) return 0;
    return data.count;
}

/**
 * @brief 清除全部 WiFi 配置（写入无效 magic），下次开机进入配网模式
 */
bool WifiStore_Clear(void)
{
    wifi_store_data_t data;
    memset(&data, 0, sizeof(data));   // magic=0 ≠ WIFI_STORE_MAGIC，判定为无配置

    if (!wifi_store_save(&data)) return false;

    LOG_I("WiFi 配置已清除，下次开机进入配网模式");
    return true;
}
