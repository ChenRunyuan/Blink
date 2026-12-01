/**
 * @file app_cmd.cpp
 * @brief 应用层串口指令实现
 * @details 本文件集中实现 status/led/buzzer/wifi/wifiscan/wifiset/wifidel/blinker/reboot，
 *          并在 AppCmd_Init() 中注册。cmd/uart 模块不需要知道任何业务含义。
 */

#include "app_cmd.h"

#include <Arduino.h>
#include <WiFi.h>

#include "cmd.h"
#include "Log.h"
#include "led.h"
#include "loop_sched.h"
#include "buzzer.h"
#include "wifi_manager.h"
#include "wifi_store.h"
#include "blinker_app.h"
#include "time_fmt.h"

static LedHandle *s_led = NULL;         // 状态灯实例（由 AppCmd_Init 注入）
static BuzzerHandle *s_buzzer = NULL;   // 蜂鸣器实例（由 AppCmd_Init 注入）

/**
 * @brief status：打印当前运行状态（WiFi、云端、LED、内存、运行时间）
 * @param cmd 已解析命令（本命令不使用参数）
 * @return 始终返回 true
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static bool cmd_status(const CmdLine_t *cmd)
{
    (void)cmd;

    Serial.println("=== 设备状态 ===");

    unsigned long uptimeSec = millis() / 1000UL;
    char uptimeText[64];
    TimeFmt_FormatUptime(uptimeSec, uptimeText, sizeof(uptimeText));
    Serial.print("运行时间: ");
    Serial.println(uptimeText);

    unsigned long freeKb = ESP.getFreeHeap() / 1024UL;
    Serial.print("空闲内存: ");
    Serial.print(freeKb);
    Serial.println(" KB");

    unsigned long minKb = ESP.getMinFreeHeap() / 1024UL;
    Serial.print("历史最低空闲内存: ");
    Serial.print(minKb);
    Serial.println(" KB");

    Serial.print("WiFi: ");
    if (Wifi_IsConfigMode())
        Serial.println("配网模式（AP 热点）");
    else if (wifi_is_connected())
        Serial.println("已连接");
    else if (Wifi_IsConnecting())
        Serial.println("连接中");
    else
        Serial.println("未连接");

    Serial.print("已保存 WiFi: ");
    Serial.print(WifiStore_Count());
    Serial.print("/");
    Serial.println(WIFI_STORE_MAX_APS);

    if (wifi_is_connected())
    {
        Serial.print("当前 WiFi: ");
        Serial.print(Wifi_GetSsid());
        Serial.print(" (");
        Serial.print((int)WiFi.RSSI());
        Serial.println(" dBm)");
    }

    Serial.print("点灯云: ");
    if (!BlinkerApp_IsReady())
        Serial.println("未启动（无 WiFi 配置或尚未连上 WiFi）");
    else if (BlinkerApp_IsLocalMode())
        Serial.println("本地独立模式（云端降级，每 5 分钟后台重连）");
    else if (BlinkerApp_IsConnected())
        Serial.println("已连接");
    else
        Serial.println("已启动但云端未连接");

    Serial.print("LED: ");
    if (Led_IsManual(s_led))
        Serial.println("手动接管（常亮/常灭）");
    else
        Serial.println("自动状态灯（自检/配网/WiFi/云端）");

#if LOOP_SCHED_PROFILE
    loopSchedDumpProfile(Serial);
#endif

    return true;
}

/**
 * @brief led：手动控制 LED
 * @param cmd 参数：on / off / toggle；不带参数则只查询
 * @return 参数合法返回 true，否则 false
 * @details 手动控制后会同步点灯 App 的 btn-led 开关状态。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static bool cmd_led(const CmdLine_t *cmd)
{
    if (!cmd->hasArg)
    {
        Serial.print("LED 当前模式: ");
        Serial.println(Led_IsManual(s_led) ? "手动接管" : "自动状态灯");
        Serial.println("用法: led on | led off | led toggle");
        return true;
    }

    if (Cmd_NameEq(cmd->arg, "ON") || Cmd_NameEq(cmd->arg, "1"))
    {
        Led_ManualSet(s_led, true);
        BlinkerApp_NotifyLedState(true);
        Serial.println("LED -> 常亮（手动接管）");
        return true;
    }

    if (Cmd_NameEq(cmd->arg, "OFF") || Cmd_NameEq(cmd->arg, "0"))
    {
        Led_ManualSet(s_led, false);
        BlinkerApp_NotifyLedState(false);
        Serial.println("LED -> 常灭（手动接管）");
        return true;
    }

    if (Cmd_NameEq(cmd->arg, "TOGGLE"))
    {
        bool on = Led_ManualToggle(s_led);
        BlinkerApp_NotifyLedState(on);
        Serial.print("LED -> ");
        Serial.println(on ? "常亮（手动接管）" : "常灭（手动接管）");
        return true;
    }

    Serial.println("参数错误。用法: led on | led off | led toggle");
    return false;
}

/**
 * @brief buzzer：让蜂鸣器响 N 声
 * @param cmd 参数：响的次数，1~5，缺省 1
 * @return 参数合法返回 true
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static bool cmd_buzzer(const CmdLine_t *cmd)
{
    int times = cmd->hasArg ? atoi(cmd->arg) : 1;
    if (times < 1) times = 1;
    if (times > 5) times = 5;

    buzzer_beep(s_buzzer, 2000, (unsigned int)times);

    Serial.print("蜂鸣器: 响 ");
    Serial.print(times);
    Serial.println(" 声");
    return true;
}

/**
 * @brief wifi：查询 WiFi 状态 / 进入配网 / 清除已保存配置
 * @param cmd 参数：status（默认）、config、clear
 * @return 参数合法返回 true
 * @details
 *   - wifi status：查看当前 WiFi 状态与已保存数量；
 *   - wifi list：列出已保存的 WiFi；
 *   - wifi config：立即进入 AP 配网模式（等同长按 BOOT0）；
 *   - wifi clear：清除全部已保存的 SSID/密码，重启后生效。
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static bool cmd_wifi(const CmdLine_t *cmd)
{
    if (!cmd->hasArg || Cmd_NameEq(cmd->arg, "STATUS"))
    {
        Serial.print("WiFi: ");
        if (Wifi_IsConfigMode())
            Serial.println("配网模式（AP 热点）");
        else if (wifi_is_connected())
            Serial.println("已连接");
        else if (Wifi_IsConnecting())
            Serial.println("连接中");
        else
            Serial.println("未连接");

        Serial.println("用法: wifi status | wifi list | wifi config | wifi clear");
        Serial.println("串口配网: wifiscan 扫描 | wifiset,SSID,密码 保存 | wifidel,SSID 删除");
        return true;
    }

    if (Cmd_NameEq(cmd->arg, "LIST"))
    {
        WifiStoreAp_t list[WIFI_STORE_MAX_APS];
        uint8_t n = WifiStore_List(list, WIFI_STORE_MAX_APS);
        Serial.print("已保存 ");
        Serial.print(n);
        Serial.print("/");
        Serial.print(WIFI_STORE_MAX_APS);
        Serial.println(" 个 WiFi：");
        for (uint8_t i = 0; i < n; ++i)
        {
            Serial.print("  ");
            Serial.print(i + 1);
            Serial.print(") ");
            Serial.println(list[i].ssid);
        }
        if (n == 0) Serial.println("  （无）");
        return true;
    }

    if (Cmd_NameEq(cmd->arg, "CONFIG") || Cmd_NameEq(cmd->arg, "CFG"))
    {
        Serial.println("正在进入 AP 配网模式...");
        Wifi_StartConfigMode();
        return true;
    }

    if (Cmd_NameEq(cmd->arg, "CLEAR"))
    {
        if (WifiStore_Clear())
            Serial.println("已清除全部 WiFi 配置，重启后进入配网模式");
        else
            Serial.println("清除失败，请检查串口日志");
        return true;
    }

    Serial.println("参数错误。用法: wifi status | wifi list | wifi config | wifi clear");
    return false;
}

/**
 * @brief wifiscan：扫描附近 WiFi，串口配网前用来确认 SSID
 * @param cmd 已解析命令（本命令不使用参数）
 * @return 始终返回 true
 * @details
 *   异步两段式，避免同步扫描阻塞主循环约 2 秒（按键/LED/蜂鸣器会停摆）：
 *     1) 第一次输入：发起异步扫描并立即返回；
 *     2) 再次输入：取结果打印（仍在扫描则提示稍候）。
 * @author cry
 * @date 2026-11-30
 * @version 2.0
 */
static bool cmd_wifiscan(const CmdLine_t *cmd)
{
    (void)cmd;

    int n = WiFi.scanComplete();

    // 第一段：没有进行中的扫描、也没有待取的结果 → 发起一次异步扫描
    if (n != WIFI_SCAN_RUNNING && n < 0)
    {
        WiFi.scanDelete();                  // 清掉可能残留的旧结果
        if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED)
        {
            Serial.println("扫描启动失败，请重试");
            return true;
        }
        Serial.println("已发起扫描，请稍后（约 2 秒）再次输入 wifiscan 查看结果");
        return true;
    }

    // 还在扫描中：不阻塞，让用户稍后再来取
    if (n == WIFI_SCAN_RUNNING)
    {
        Serial.println("正在扫描中，请稍后再次输入 wifiscan 查看结果");
        return true;
    }

    // 第二段：扫描完成，打印结果并释放扫描缓存
    if (n <= 0)
    {
        Serial.println("未扫描到 WiFi，或扫描失败");
        WiFi.scanDelete();
        return true;
    }

    Serial.print("共发现 ");
    Serial.print(n);
    Serial.println(" 个 WiFi：");

    for (int i = 0; i < n; ++i)
    {
        Serial.print("  ");
        Serial.print(i + 1);
        Serial.print(") ");

        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0)
        {
            Serial.print("(隐藏网络)");
        }
        else
        {
            Serial.print(ssid);
        }

        Serial.print("  RSSI=");
        Serial.print(WiFi.RSSI(i));
        Serial.println(" dBm");
    }

    WiFi.scanDelete();
    Serial.println("用法: wifiset,SSID,密码   （保存后自动重启）");
    return true;
}

/**
 * @brief wifiset：通过串口直接设置 WiFi 的 SSID 和密码
 * @param cmd 参数格式：SSID,密码
 * @return 参数合法并保存成功返回 true
 * @details
 *   示例：
 *     wifiset,ChinaNet-ABCD,12345678
 *     wifiset My WiFi,12345678
 *   第一个逗号前是 SSID，后面全部是密码（密码中可以继续包含逗号）。
 *   空密码表示开放网络。保存成功后立即重启，由 WiFi 模块自动连接。
 *   出于安全考虑，串口不会回显密码，只打印密码长度。
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static bool cmd_wifiset(const CmdLine_t *cmd)
{
    if (!cmd->hasArg || cmd->arg[0] == '\0')
    {
        Serial.println("用法: wifiset,SSID,密码");
        Serial.println("示例: wifiset,ChinaNet-ABCD,12345678");
        return true;
    }
    const char *comma = strchr(cmd->arg, ',');
    if (comma == NULL)
    {
        Serial.println("格式错误：SSID 和密码之间需要逗号");
        Serial.println("用法: wifiset,SSID,密码");
        return true;
    }

    // SSID 取第一个逗号之前的内容
    size_t ssidLen = (size_t)(comma - cmd->arg);
    while (ssidLen > 0 && cmd->arg[ssidLen - 1] == ' ')
    {
        ssidLen--;   // 去掉 SSID 尾部多余空格
    }

    if (ssidLen == 0)
    {
        Serial.println("SSID 不能为空");
        return true;
    }
    if (ssidLen >= WIFI_STORE_SSID_LEN)
    {
        Serial.print("SSID 太长，最大 ");
        Serial.print(WIFI_STORE_SSID_LEN - 1);
        Serial.println(" 个字符");
        return true;
    }

    // 密码取第一个逗号之后的全部内容；跳过逗号后的一个或多个空格
    const char *pass = comma + 1;
    while (*pass == ' ')
    {
        pass++;
    }

    size_t passLen = strlen(pass);
    if (passLen >= WIFI_STORE_PASS_LEN)
    {
        Serial.print("密码太长，最大 ");
        Serial.print(WIFI_STORE_PASS_LEN - 1);
        Serial.println(" 个字符");
        return true;
    }

    char ssid[WIFI_STORE_SSID_LEN];
    char password[WIFI_STORE_PASS_LEN];

    memcpy(ssid, cmd->arg, ssidLen);
    ssid[ssidLen] = '\0';

    memcpy(password, pass, passLen + 1);   // 连同结尾 '\0' 一起复制

    Serial.print("准备保存 WiFi -> SSID: ");
    Serial.print(ssid);
    Serial.print("，密码长度: ");
    Serial.println(passLen);

    if (!WifiStore_Add(ssid, password))
    {
        if (WifiStore_Count() >= WIFI_STORE_MAX_APS)
            Serial.println("保存失败：已保存 5 个 WiFi，请先用 wifidel,SSID 删除一个");
        else
            Serial.println("保存失败，请检查串口日志");
        return false;
    }

    Serial.print("WiFi 已保存（共 ");
    Serial.print(WifiStore_Count());
    Serial.print("/");
    Serial.print(WIFI_STORE_MAX_APS);
    Serial.println(" 个），正在重启并自动连接...");
    Serial.flush();
    delay(300);
    ESP.restart();
    return true;
}

/**
 * @brief wifidel：删除一组已保存的 WiFi
 * @param cmd 参数：要删除的 SSID（完整名称，可含空格）
 * @return 删除成功或参数错误时返回 true
 * @details 删除后不会立即断开当前连接，下次开机生效。
 */
static bool cmd_wifidel(const CmdLine_t *cmd)
{
    if (!cmd->hasArg || cmd->arg[0] == '\0')
    {
        Serial.println("用法: wifidel,SSID");
        return true;
    }

    if (!WifiStore_Remove(cmd->arg))
    {
        Serial.print("未找到已保存的 WiFi: ");
        Serial.println(cmd->arg);
        return true;
    }

    Serial.print("已删除 WiFi: ");
    Serial.print(cmd->arg);
    Serial.println("（下次开机生效）");
    return true;
}

/**
 * @brief blinker：查询点灯云连接状态
 * @param cmd 已解析命令（本命令不使用参数）
 * @return 始终返回 true
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static bool cmd_blinker(const CmdLine_t *cmd)
{
    (void)cmd;

    Serial.print("点灯云: ");
    if (!BlinkerApp_IsReady())
        Serial.println("未启动");
    else if (BlinkerApp_IsLocalMode())
        Serial.println("本地独立模式（云端降级，每 5 分钟后台重连）");
    else if (BlinkerApp_IsConnected())
        Serial.println("已连接");
    else
        Serial.println("已启动，云端未连接");

    return true;
}

/**
 * @brief reboot：重启设备
 * @param cmd 已解析命令（本命令不使用参数）
 * @return 正常不会返回；返回 true 仅用于避免编译器告警
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
static bool cmd_reboot(const CmdLine_t *cmd)
{
    (void)cmd;

    Serial.println("设备即将重启...");
    Serial.flush();
    ESP.restart();
    return true;
}

/**
 * @brief 注册本工程的串口调试指令
 * @author cry
 * @date 2026-11-29
 * @version 1.0
 */
/**
 * @brief 注册一条命令并在失败时记录日志（注册表满/参数无效）
 */
static void registerCmd(const char *name, CmdHandler_t handler, const char *desc)
{
    if (!Cmd_Register(name, handler, desc))
        LOG_E("[cmd] 注册命令 %s 失败（表满或参数无效）", name);
}

void AppCmd_Init(LedHandle *led, BuzzerHandle *buzzer)
{
    s_led    = led;
    s_buzzer = buzzer;

    registerCmd("status",   cmd_status,   "查看 WiFi/云端/LED/内存/运行时间");
    registerCmd("led",      cmd_led,      "控制 LED: led on|off|toggle");
    registerCmd("buzzer",   cmd_buzzer,   "蜂鸣器响 N 声: buzzer [1-5]");
    registerCmd("wifi",     cmd_wifi,     "WiFi: wifi status|list|config|clear");
    registerCmd("wifiscan", cmd_wifiscan, "扫描附近 WiFi（串口配网前使用）");
    registerCmd("wifiset",  cmd_wifiset,  "串口配网: wifiset,SSID,密码");
    registerCmd("wifidel",  cmd_wifidel,  "删除已保存 WiFi: wifidel,SSID");
    registerCmd("blinker",  cmd_blinker,  "查看点灯云连接状态");
    registerCmd("reboot",   cmd_reboot,   "重启设备");
}
