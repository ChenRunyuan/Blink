/**
 * @file TimeFmtDemo.ino
 * @brief BlinkTimeFmt 使用示例：每秒打印一次格式化后的运行时长
 */

#include <time_fmt.h>

void setup()
{
    Serial.begin(115200);
    TimeFmt_Init(NULL);              // 传 NULL 表示不联网对时
}

void loop()
{
    static uint32_t lastMs = 0;

    if (millis() - lastMs >= 1000) {
        lastMs = millis();

        char buf[64];
        TimeFmt_FormatUptime(millis() / 1000, buf, sizeof(buf));

        Serial.print("运行时长: ");
        Serial.println(buf);
    }
}
