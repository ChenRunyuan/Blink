/**
 * @file LedDemo.ino
 * @brief BlinkLed 使用示例：上电自检后循环切换几种灯效
 * @details 本库支持多实例：每路 LED 一个 LedHandle，可同时创建多个。
 */

#include <led.h>

static LedHandle s_led;   // 第 1 路 LED

void setup()
{
    Serial.begin(115200);
    Led_Attach(&s_led, 2, HIGH);       // 绑定 GPIO2、高电平点亮，并启动上电自检
}

void loop()
{
    Led_Tick(&s_led);                  // 推进灯效（等价于“灯效任务”）

    static uint32_t lastMs = 0;
    static uint8_t step = 0;

    if (millis() - lastMs >= 3000) {
        lastMs = millis();
        switch (step) {
            case 0:  Led_SetPattern(&s_led, LED_PATTERN_SLOW_BLINK);   break;
            case 1:  Led_SetPattern(&s_led, LED_PATTERN_FAST_BLINK);   break;
            case 2:  Led_SetPattern(&s_led, LED_PATTERN_BREATH);       break;
            default: Led_SetPattern(&s_led, LED_PATTERN_DOUBLE_BLINK); break;
        }
        step = (uint8_t)((step + 1) % 4);
    }
}
