/**
 * @file BuzzerDemo.ino
 * @brief BlinkBuzzer 使用示例：开机响两声，之后每 5 秒响一声
 * @details 本库支持多实例：每个蜂鸣器一个 BuzzerHandle，可同时创建多个。
 */

#include <buzzer.h>

static BuzzerHandle s_buzzer;   // 第 1 路蜂鸣器

void setup()
{
    Serial.begin(115200);
    // 引脚、响/静电平、每声响/静时长均由调用方传入
    Buzzer_Attach(&s_buzzer, 19, LOW, HIGH, 100, 100);

    buzzer_beep(&s_buzzer, 2000, 2);    // 响 2 声（对有源蜂鸣器 freq 无意义）
}

void loop()
{
    Buzzer_Tick(&s_buzzer);             // 推进响/静相位

    static uint32_t lastMs = 0;

    if (millis() - lastMs >= 5000) {
        lastMs = millis();
        if (!buzzer_is_busy(&s_buzzer)) {   // 避免和正在播放的提示音叠加
            buzzer_beep(&s_buzzer, 2000, 1);
        }
    }
}
