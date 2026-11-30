/**
 * @file KeyDemo.ino
 * @brief BlinkKey 使用示例：把按下/短按/长按/双击事件打印到串口
 * @details 本库不依赖调度器，在 loop 里调用 Key_Tick 即可。
 */

#include <key.h>

static void onPress(void)  { Serial.println("按下"); }
static void onShort(void)  { Serial.println("短按"); }
static void onLong(void)   { Serial.println("长按"); }
static void onDouble(void) { Serial.println("双击"); }

void setup()
{
    Serial.begin(115200);

    Key_Init();                    // 引脚初始化
    Key_RegEvent(KEY_EVENT_PRESS,  onPress);
    Key_RegEvent(KEY_EVENT_SHORT,  onShort);
    Key_RegEvent(KEY_EVENT_LONG,   onLong);
    Key_RegEvent(KEY_EVENT_DOUBLE, onDouble);
}

void loop()
{
    Key_Tick();                    // 按键扫描与事件分发
}
