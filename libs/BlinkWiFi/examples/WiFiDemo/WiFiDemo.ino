/**
 * @file WiFiDemo.ino
 * @brief BlinkWiFi 使用示例：有配置自动连接，无配置进入 AP 配网
 * @details
 *   首次运行：手机连接热点 ESP_XXXXXX（密码 espXXXXXX），浏览器会自动弹出配网页
 *   （或手动访问 http://192.168.4.1），选择 WiFi、输入密码、保存后设备自动重启。
 *   本库不依赖调度器，在 loop 里调用 Wifi_Tick 即可。
 */

#include <WiFi.h>
#include <wifi_manager.h>

// STA 刚连上成功时触发一次
static void onConnected(void)
{
    Serial.print("WiFi 已连接，IP = ");
    Serial.println(WiFi.localIP());
}

void setup()
{
    Serial.begin(115200);

    Wifi_RegConnectHook(onConnected);
    Wifi_Init();                     // 有配置自动连接；无配置进入 AP 配网
}

void loop()
{
    Wifi_Tick();                     // 处理连接超时、配网网页、DNS、失联自愈

    static uint32_t lastMs = 0;

    if (millis() - lastMs >= 5000) {
        lastMs = millis();
        Serial.println(wifi_is_connected() ? "WiFi: 已连接" : "WiFi: 未连接");
    }
}
