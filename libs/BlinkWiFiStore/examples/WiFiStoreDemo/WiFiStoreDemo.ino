/**
 * @file WiFiStoreDemo.ino
 * @brief BlinkWiFiStore 使用示例：没有配置时写入测试值，再枚举打印
 */

#include <wifi_store.h>

void setup()
{
    Serial.begin(115200);
    delay(200);

    WifiStoreAp_t list[WIFI_STORE_MAX_APS];
    uint8_t n = WifiStore_List(list, WIFI_STORE_MAX_APS);

    if (n == 0) {
        Serial.println("没有已保存的配置，写入测试值");
        WifiStore_Add("TestSSID", "12345678");
        n = WifiStore_List(list, WIFI_STORE_MAX_APS);
    }

    Serial.print("共保存 ");
    Serial.print(n);
    Serial.println(" 个 WiFi：");
    for (uint8_t i = 0; i < n; ++i) {
        Serial.print("  ");
        Serial.println(list[i].ssid);
    }

    // 删除一个：WifiStore_Remove("TestSSID");
    // 恢复出厂：WifiStore_Clear();
}

void loop()
{
}
