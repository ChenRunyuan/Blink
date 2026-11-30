/**
 * @file WiFiStoreDemo.ino
 * @brief BlinkWiFiStore 使用示例：没有配置时写入测试值，再读出来打印
 */

#include <wifi_store.h>

void setup()
{
    Serial.begin(115200);
    delay(200);

    char ssid[WIFI_STORE_SSID_LEN];
    char pass[WIFI_STORE_PASS_LEN];

    if (!WifiStore_Load(ssid, pass)) {
        Serial.println("没有已保存的配置，写入测试值");
        WifiStore_Save("TestSSID", "12345678");
    }

    if (WifiStore_Load(ssid, pass)) {
        Serial.print("读取成功，SSID = ");
        Serial.println(ssid);
    } else {
        Serial.println("读取失败");
    }

    // 恢复出厂：WifiStore_Clear();
}

void loop()
{
}
