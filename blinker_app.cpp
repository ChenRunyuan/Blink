/**
 * @file blinker_app.cpp
 * @brief 点灯科技（Blinker）云接入实现（WiFi 接入方式，循环任务版）
 * @details
 *   实现 blinker_app.h 的接口：
 *     1) 通过 wifi_manager 提供的只读接口获取已配网的 SSID/密码；
 *     2) 等 WiFi 真正连上后再调用 Blinker.begin(auth, ssid, pass)，避免与配网模块
 *        同时执行 WiFi.begin 造成互相打断；
 *     3) 注册 btn-led / btn-buzzer 两个组件，物理按键事件经 Blinker.notify 上报；
 *     4) 配网模式（Wifi_IsConfigMode）期间暂停 Blinker，防止把 AP 模式切回 STA。
 *
 *   本文件不依赖 FreeRTOS，所有逻辑都在 Arduino loop 任务里串行执行，
 *   因此可以直接用于 ESP8266 / ESP32。
 *
 *   为什么不用独立任务？
 *     ESP8266 没有 ESP32 那样的双核 FreeRTOS 任务接口；为了保持同一套代码
 *     可移植到 ESP8266，Blinker 的 begin/run 仍然由主循环任务驱动。
 *     如果某个版本的 Blinker 库在重连时阻塞较久，主循环会短暂变慢，
 *     这是 ESP8266 单任务模型的固有限制。
 *
 *   依赖 blinker_app.h、wifi_manager、led、buzzer、Blinker 库。
 */

#define BLINKER_WIFI

#include <Blinker.h>

#include "blinker_app.h"
#include "wifi_manager.h"
#include "led.h"
#include "buzzer.h"
#include "Log.h"

// BlinkerButton 构造函数需要可写 char*，故用数组而不是字符串字面量
static char s_led_widget[]    = BLINKER_LED_WIDGET;
static char s_buzzer_widget[] = BLINKER_BUZZER_WIDGET;

static BlinkerButton s_led_btn(s_led_widget);
static BlinkerButton s_buzzer_btn(s_buzzer_widget);

/* ==================== 内部状态 ==================== */

static bool s_started = false;            // 是否已调用 Blinker.begin
static bool s_led_sync_pending = false;   // 是否有 LED 状态待同步到 App
static bool s_cloud_logged = false;       // 是否已经打印过“云端连接成功”

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief 设置 LED 为稳定亮/灭（手动接管，状态灯任务暂停刷灯）
 * @param on true=亮，false=灭
 * @note 本函数运行在 loop 任务（Blinker 回调也由 loop 调用），所以可以直接操作 LED。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static void blinker_led_apply(bool on)
{
    s_led_sync_pending = false; // App 主动控制，App 自身状态已一致
    Led_ManualSet(on);
}

/**
 * @brief App 上的 LED 按钮回调（on/off 直接设置；其它状态如 tap 则翻转）
 * @param state 点灯 App 下发的按钮状态
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static void blinker_led_callback(const String &state)
{
    if (state == BLINKER_CMD_ON)
        blinker_led_apply(true);
    else if (state == BLINKER_CMD_OFF)
        blinker_led_apply(false);
    else
        blinker_led_apply(!Led_IsOn());

    s_led_btn.print(Led_IsOn() ? BLINKER_CMD_ON : BLINKER_CMD_OFF);
    LOG_I("[blinker] App 控制 LED: %s", Led_IsOn() ? "开" : "关");
}

/**
 * @brief App 上的蜂鸣器按钮回调：响一声
 * @param state 点灯 App 下发的按钮状态（本功能不区分）
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static void blinker_buzzer_callback(const String &state)
{
    (void)state;
    buzzer_beep(2000, 1);
    Blinker.notify("蜂鸣器：响一声");
    LOG_I("[blinker] App 控制蜂鸣器: 响一声");
}

/**
 * @brief Blinker 主循环任务（注册在 loop_sched 中）
 * @details
 *   执行逻辑：
 *     1. 配网模式下直接返回，避免 Blinker 把 AP 模式切回 STA；
 *     2. WiFi 未连上时返回，等配网模块先完成连接；
 *     3. WiFi 连上后只执行一次 Blinker.begin()，并注册 App 组件；
 *     4. 每轮调用 Blinker.run() 处理云端消息；
 *     5. 云端刚连上时补发一次当前 LED 状态；
 *     6. 正确处理断线重连与首次连接。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
void BlinkerApp_Task(void)
{
    // 配网模式/没有 WiFi 配置：不启动或继续 Blinker，防止和 AP 模式抢 WiFi。
    if (Wifi_IsConfigMode() || Wifi_GetSsid()[0] == '\0')
    {
        return;
    }

    if (!s_started)
    {
        // 等 WiFi 真正连上再交给 Blinker，避免与配网模块的 WiFi.begin 互相打断。
        if (!wifi_is_connected())
        {
            return;
        }

        Blinker.begin(BLINKER_AUTH_KEY, Wifi_GetSsid(), Wifi_GetPassword());
        s_led_btn.attach(blinker_led_callback);
        s_buzzer_btn.attach(blinker_buzzer_callback);
        s_started = true;
        s_led_sync_pending = true;   // 云端连接后补发一次当前 LED 状态

        LOG_I("[blinker] Blinker 已启动，正在连接云端");
    }

    Blinker.run();

    bool cloud_connected = Blinker.mConnected();

    // 只有真正拿到云端连接后才打印“连接成功”，避免和 LED 状态日志顺序冲突。
    if (cloud_connected && !s_cloud_logged)
    {
        LOG_I("[blinker] 云端连接成功");
        s_cloud_logged = true;
    }
    else if (!cloud_connected)
    {
        s_cloud_logged = false;
    }

    /* 云端刚连上时，把物理按键改过的 LED 状态补发给 App */
    if (s_led_sync_pending && cloud_connected)
    {
        bool on = Led_IsOn();
        s_led_btn.print(on ? BLINKER_CMD_ON : BLINKER_CMD_OFF);
        s_led_sync_pending = false;
        LOG_I("[blinker] 已同步 LED 状态到 App: %s", on ? "开" : "关");
    }
}

/**
 * @brief 初始化点灯云接入（读取 WiFi 配置、注册主循环任务）
 * @details 没有已保存 WiFi 时不启动 Blinker；配网完成并重启后会自动接入。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
void BlinkerApp_Init(void)
{
    if (Wifi_GetSsid()[0] == '\0')
    {
        LOG_I("[blinker] 尚未配网，暂不启动；配网完成并重启后自动接入");
    }
}

/**
 * @brief 是否已启动 Blinker
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 * @return 已启动返回 true
 */
bool BlinkerApp_IsReady(void)
{
    return s_started;
}

/**
 * @brief 云端是否已真正连接
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 * @return 已 begin 且底层 MQTT 已连接返回 true
 */
bool BlinkerApp_IsConnected(void)
{
    return s_started && Blinker.mConnected();
}

/**
 * @brief 上报物理按键事件到点灯 App
 * @param evt 事件描述（"短按" / "长按" / "双击"）
 * @details 未启动 Blinker 时直接忽略，避免无意义的网络调用。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
void BlinkerApp_NotifyKeyEvent(const char *evt)
{
    if (evt == NULL || !s_started) return;

    char msg[64];
    snprintf(msg, sizeof(msg), "按键：%s", evt);
    Blinker.notify(msg);
}

/**
 * @brief 同步 LED 开关状态到 App 的 btn-led 组件
 * @param on true=亮，false=灭
 * @note 物理按键翻转 LED 后调用；未启动 Blinker 时只记录状态，
 *       等 begin/云端连接成功后由 blinkerTask 补发一次当前状态。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
void BlinkerApp_NotifyLedState(bool on)
{
    s_led_sync_pending = true;

    if (!s_started) return;

    if (Blinker.mConnected())
    {
        s_led_btn.print(on ? BLINKER_CMD_ON : BLINKER_CMD_OFF);
        s_led_sync_pending = false;
    }
}
