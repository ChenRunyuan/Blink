/**
 * @file device_config.h
 * @brief 设备硬件与点灯 App 映射的统一外部配置
 * @details
 *   本工程所有“与具体硬件接线、点灯 App 控件名相关”的配置都集中在这里：
 *     - LED：引脚、点亮电平
 *     - 按键：引脚、有效电平、上拉方式、消抖/长按/双击阈值
 *     - 蜂鸣器：引脚、响/静电平、每声响/静时长
 *     - 串口：波特率
 *     - 点灯 App：LED / 蜂鸣器组件的数据键名
 *
 *   libs/ 下的硬件库不再包含任何具体引脚或电平定义，只提供 Init/Tick 接口，
 *   由 src/init.cpp 在初始化时把本文件的配置传进去。因此：
 *     - 改引脚、改极性、改按键阈值、改 App 控件名：只改本文件；
 *     - 不需要修改 libs/ 下任何库代码。
 *
 *   详细取值说明见 docs/CONFIG.md。
 */
#ifndef __DEVICE_CONFIG_H__
#define __DEVICE_CONFIG_H__

#include <Arduino.h>

/* ==================== LED ==================== */

/** LED 信号脚（GPIO 编号）。常见 ESP32 开发板板载 LED 为 GPIO2。 */
#define DEV_LED_PIN                 2

/** LED 点亮电平：HIGH=高电平点亮（共阴/直连），LOW=低电平点亮（共阳/灌电流）。 */
#define DEV_LED_ACTIVE_LEVEL        HIGH

/* ==================== 按键 ==================== */

/** 按键信号脚（GPIO 编号）。BOOT 按键一般为 GPIO0。 */
#define DEV_KEY_PIN                 0

/** 按键按下时的电平：按下接 GND 用 LOW，按下接 VCC 用 HIGH。 */
#define DEV_KEY_ACTIVE_LEVEL        LOW

/** 是否启用芯片内部上拉：1=INPUT_PULLUP，0=INPUT（外部已有上拉/下拉时使用）。 */
#define DEV_KEY_USE_PULLUP          1

/** 消抖稳定时间（毫秒），建议 10~50。 */
#define DEV_KEY_DEBOUNCE_MS         20

/** 长按阈值（毫秒）：按住达到该时长触发一次长按，建议 1000~3000。 */
#define DEV_KEY_LONG_MS             1500

/** 双击窗口（毫秒）：两次按下间隔小于该值算双击，建议 200~600。 */
#define DEV_KEY_DOUBLE_MS           400

/* ==================== 蜂鸣器 ==================== */

/** 蜂鸣器信号脚（GPIO 编号）。 */
#define DEV_BUZZER_PIN              19

/** 蜂鸣器“响”时的电平：低电平触发模块用 LOW，高电平触发用 HIGH。 */
#define DEV_BUZZER_ON_LEVEL         LOW

/** 蜂鸣器“静音”时的电平，通常与 DEV_BUZZER_ON_LEVEL 相反。 */
#define DEV_BUZZER_OFF_LEVEL        HIGH

/** 每声“响”的持续时长（毫秒），建议 50~500。 */
#define DEV_BUZZER_ON_MS            100

/** 两声之间的“静”间隔（毫秒），建议 50~500。 */
#define DEV_BUZZER_OFF_MS           100

/* ==================== 串口 ==================== */

/** 调试串口波特率。 */
#define DEV_UART_BAUD               115200

/* ==================== 点灯 App 组件映射 ==================== */

/**
 * App 组件“数据键名”，必须与点灯 App 编辑界面里填写的完全一致。
 * 例如 App 里添加的按键组件数据键名是 btn-led，这里就填 "btn-led"。
 */
#define DEV_APP_LED_WIDGET          "btn-led"
#define DEV_APP_BUZZER_WIDGET       "btn-buzzer"

#endif // __DEVICE_CONFIG_H__
