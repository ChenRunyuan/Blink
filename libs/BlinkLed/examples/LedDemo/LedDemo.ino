/**
 * @file LedDemo.ino
 * @brief BlinkLed 使用示例：上电自检后循环切换几种灯效
 * @details 本库不依赖调度器，也可以按需把 Led_Tick 注册进自己的调度器。
 */

#include <led.h>

void setup()
{
    Serial.begin(115200);
    Led_Init();                    // 配置 GPIO，并启动上电自检
}

void loop()
{
    Led_Tick();                    // 推进灯效（等价于“灯效任务”）

    static uint32_t lastMs = 0;
    static uint8_t step = 0;

    if (millis() - lastMs >= 3000) {
        lastMs = millis();
        switch (step) {
            case 0:  Led_SetPattern(LED_PATTERN_SLOW_BLINK);   break;
            case 1:  Led_SetPattern(LED_PATTERN_FAST_BLINK);   break;
            case 2:  Led_SetPattern(LED_PATTERN_BREATH);       break;
            default: Led_SetPattern(LED_PATTERN_DOUBLE_BLINK); break;
        }
        step = (uint8_t)((step + 1) % 4);
    }
}
