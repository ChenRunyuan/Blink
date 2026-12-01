/**
 * @file KeyDemo.ino
 * @brief BlinkKey 使用示例：把按下/短按/长按/双击事件打印到串口
 * @details 本库支持多实例：每个按键一个 KeyHandle，可同时创建多个。
 */

#include <key.h>

static KeyHandle s_key;   // 第 1 个按键

static void onPress(void)  { Serial.println("按下"); }
static void onShort(void)  { Serial.println("短按"); }
static void onLong(void)   { Serial.println("长按"); }
static void onDouble(void) { Serial.println("双击"); }

void setup()
{
    Serial.begin(115200);

    // 引脚、有效电平、内部上拉与按键阈值均由调用方传入
    Key_Attach(&s_key, 0, LOW, true, 20, 1500, 400);
    Key_RegEvent(&s_key, KEY_EVENT_PRESS,  onPress);
    Key_RegEvent(&s_key, KEY_EVENT_SHORT,  onShort);
    Key_RegEvent(&s_key, KEY_EVENT_LONG,   onLong);
    Key_RegEvent(&s_key, KEY_EVENT_DOUBLE, onDouble);
}

void loop()
{
    Key_Tick(&s_key);                  // 按键扫描与事件分发
}
