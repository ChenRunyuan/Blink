/**
 * @file LogDemo.ino
 * @brief BlinkLog 库使用示例
 * @details
 *   演示 LOG_I / LOG_W / LOG_E / LOG_BARE 四个宏。
 *   如需关闭某些级别，可在包含 Log.h 之前定义 CURRENT_LOG_LEVEL（0~3）：
 *     #define CURRENT_LOG_LEVEL 2   // 只保留 WARN / ERROR
 *   如需彩色输出，定义 LOG_USE_COLOR 为 1：
 *     #define LOG_USE_COLOR 1
 */

#include <Log.h>

void setup()
{
    Serial.begin(115200);
    delay(200);

    LOG_I("BlinkLog 启动，当前日志级别 = %d", CURRENT_LOG_LEVEL);
    LOG_W("这是一条警告，数值 = %d", 42);
    LOG_E("这是一条错误，字符串 = %s", "demo");
    LOG_BARE("无换行输出...");
    LOG_BARE("完成\n");
}

void loop()
{
    static uint32_t lastMs = 0;

    if (millis() - lastMs >= 1000) {
        lastMs = millis();
        LOG_I("运行中，已运行 %lu ms", (unsigned long)millis());
    }
}
