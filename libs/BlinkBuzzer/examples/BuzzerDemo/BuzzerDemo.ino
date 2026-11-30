/**
 * @file BuzzerDemo.ino
 * @brief BlinkBuzzer 使用示例：开机响两声，之后每 5 秒响一声
 * @details 本库不依赖调度器，在 loop 里调用 Buzzer_Tick 即可。
 */

#include <buzzer.h>

void setup()
{
    Serial.begin(115200);
    Buzzer_Init();                     // 引脚初始化，默认静音

    buzzer_beep(2000, 2);              // 响 2 声（对有源蜂鸣器 freq 无意义）
}

void loop()
{
    Buzzer_Tick();                     // 推进响/静相位

    static uint32_t lastMs = 0;

    if (millis() - lastMs >= 5000) {
        lastMs = millis();
        if (!buzzer_is_busy()) {       // 避免和正在播放的提示音叠加
            buzzer_beep(2000, 1);
        }
    }
}
