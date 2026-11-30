/**
 * @file wifi.cpp
 * @brief WiFi 配网模块实现（STA 连接 + AP 强制门户配网，移植自 ESP_MCP23017）
 * @details
 *   实现 wifi_manager.h 的接口：有已保存 WiFi 则自动连接，否则进入 AP 配网模式（加密热点 + DNS 劫持 +
 *   配网网页，网页存于 wifi_page.h）；提供连接状态查询、连接中查询、“刚连上”钩子。
 *   AP 配网网页/DNS 与连接超时、失联自愈统一由 Wifi_Tick() 推进，不依赖 FreeRTOS 或任何调度器。
 *   提示音/指示灯等状态反馈策略不在本模块（不依赖 buzzer/led），由应用层经钩子注入（见 init.cpp）。
 *   WiFi 配置存取走专用 wifi_store 模块，本文件不直接操作存储。依赖 wifi_manager.h、log、wifi_store、
 *   wifi_page、WiFi、WebServer、DNSServer。
 */

#include "wifi_manager.h"
#include "wifi_store.h"            // WiFi 配置存取走专用存储模块
#include "wifi_page.h"             // 配网网页（PROGMEM 静态 HTML，单独存放）
#include "Log.h"

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>

// 断线重连退避：5s 起，每次翻倍，最长 60s
#define WIFI_RETRY_MIN_MS 5000UL
#define WIFI_RETRY_MAX_MS 60000UL

// ---------- 内部状态 ----------
static WebServer        g_web(80);       // 配网网页服务器
static DNSServer        g_dns;           // DNS 劫持：所有域名都指向本机，实现“连上热点自动弹网页”
static bool   g_config_mode  = false;    // 是否已进入配网模式
static bool   g_connecting   = false;    // 是否正在后台连接 WiFi
static uint32_t g_connect_start = 0;     // 开始连接的时刻
static uint32_t g_lost_since = 0;        // 连续失联的起始时刻（0=未计时；失联自愈看门狗用）
static uint32_t g_config_start = 0;      // 进入配网模式的时刻（超时自动重启）
static uint32_t g_retry_at = 0;          // 下一次重连尝试的时刻
static uint32_t g_retry_delay = WIFI_RETRY_MIN_MS; // 当前退避间隔
static bool     g_retry_armed = false;   // 是否已安排重连
static void (*g_connect_hook)(void) = NULL; // “STA 刚连上成功”钩子（提示音等策略由应用层注册）
static char   g_ssid[WIFI_STORE_SSID_LEN] = {0};   // 当前要连的 WiFi 名
static char   g_pass[WIFI_STORE_PASS_LEN] = {0};   // 当前要连的 WiFi 密码

// 内部任务前向声明
static void wifiConnectTask(void);
static void wifiConfigTask(void);
static void wifiWatchdogTask(void);

// ---------- 内部工具 ----------

/**
 * @brief 读取已保存的 WiFi 配置到 g_ssid 与 g_pass
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 * @return 读取到有效配置返回 true，否则返回 false
 */
static bool wifi_load_cfg(void)
{
    return WifiStore_Load(g_ssid, g_pass);
}

/**
 * @brief 经 wifi_store 专用存储模块保存 WiFi 配置
 * @param ssid 待保存的 WiFi 名称
 * @param pass 待保存的 WiFi 密码
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static bool wifi_save_cfg(const String &ssid, const String &pass)
{
    if (WifiStore_Save(ssid.c_str(), pass.c_str())) return true;

    LOG_E("WiFi 配置保存失败");
    return false;
}

/**
 * @brief 开始后台连接指定 WiFi（状态由 Wifi_Tick 推进，连上或超时后自动停止）
 * @param ssid 要连接的 WiFi 名称
 * @param pass 要连接的 WiFi 密码
 */
static void wifi_start_connect(const char *ssid, const char *pass)
{
    // 先拷到临时缓冲：调用方可能直接传 g_ssid/g_pass，避免自己拷自己
    char tmp_ssid[WIFI_STORE_SSID_LEN];
    char tmp_pass[WIFI_STORE_PASS_LEN];
    strncpy(tmp_ssid, ssid, sizeof(tmp_ssid) - 1);
    tmp_ssid[sizeof(tmp_ssid) - 1] = '\0';
    strncpy(tmp_pass, pass, sizeof(tmp_pass) - 1);
    tmp_pass[sizeof(tmp_pass) - 1] = '\0';
    memcpy(g_ssid, tmp_ssid, sizeof(g_ssid));
    memcpy(g_pass, tmp_pass, sizeof(g_pass));

    WiFi.persistent(false);        // 凭据由本工程 wifi_store 管理，不让 SDK 再写自身 Flash（省磨损/防旧凭据）
    WiFi.setAutoReconnect(true);   // 运行中掉线由 SDK 自动重连；长时间仍失联交给自愈看门狗重启
    WiFi.mode(WIFI_STA);
    if (g_pass[0] != '\0') WiFi.begin(g_ssid, g_pass);
    else                   WiFi.begin(g_ssid);

    g_connecting = true;
    g_connect_start = millis();

    LOG_I("正在连接 WiFi: %s", g_ssid);
}

/**
 * @brief 安排下一次重连（指数退避，成功连接后复位）
 */
static void wifi_schedule_retry(void)
{
    uint32_t delayMs = g_retry_delay;
    g_retry_at = millis() + delayMs;
    g_retry_armed = true;
    LOG_W("WiFi 连接失败，%u 秒后重试", (unsigned)(delayMs / 1000UL));

    g_retry_delay *= 2;
    if (g_retry_delay > WIFI_RETRY_MAX_MS) g_retry_delay = WIFI_RETRY_MAX_MS;
}

/**
 * @brief 是否到了该主动重连的时刻
 * @return true=本次 Tick 需要发起连接
 */
static bool wifiRetryDue(void)
{
    if (g_config_mode || !g_retry_armed || g_ssid[0] == '\0') return false;

    if (wifi_is_connected())
    {
        g_retry_armed = false;
        g_retry_delay = WIFI_RETRY_MIN_MS;
        return false;
    }

    if ((int32_t)(millis() - g_retry_at) < 0) return false;

    g_retry_armed = false;
    return true;
}

// ---------- 网页处理 ----------

/**
 * @brief 处理主页请求，返回配网页面 HTML
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static void handle_root(void)
{
    g_web.send_P(200, "text/html; charset=utf-8", WIFI_PAGE_HTML);
}

/**
 * @brief 扫描周围 WiFi 并返回 JSON 列表（异步扫描，避免阻塞主循环）
 * @details
 *   浏览器第一次请求 /scan 时只“启动扫描”并立即返回 {"scanning":true}；
 *   页面每隔 500ms 再请求一次，直到拿到 {"scanning":false,"aps":[...]}。
 *   这样扫描期间 LED、按键、蜂鸣器等循环任务仍然可以正常运行。
 * @author cry
 * @date 2023-12-10
 * @version 1.1
 */
static void handle_scan(void)
{
    // scanComplete(): -1=正在扫描；-2=没有结果/上次失败；>=0=扫描完成的数量
    int n = WiFi.scanComplete();

    // 上一次异步扫描还没结束：告诉页面继续等待，不阻塞当前回调。
    if (n == WIFI_SCAN_RUNNING)
    {
        g_web.send(200, "application/json", "{\"scanning\":true}");
        return;
    }

    // 还没开始扫描，或上次扫描失败：启动一次异步扫描后立即返回。
    if (n < 0)
    {
        WiFi.scanDelete();                          // 清掉可能残留的旧结果
        if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED)
        {
            g_web.send(200, "application/json",
                       "{\"scanning\":false,\"aps\":[],\"error\":\"scan_failed\"}");
            return;
        }
        g_web.send(200, "application/json", "{\"scanning\":true}");
        return;
    }

    // 扫描已完成，n 就是扫描到的网络数量，下面把结果拼成 JSON。
    const size_t jsonSize = 2048;
    char *json = (char *)malloc(jsonSize);   // 配网偶发调用：用完即释放，避免长期占用 RAM
    if (json == NULL)
    {
        g_web.send(500, "application/json",
                   "{\"scanning\":false,\"aps\":[],\"error\":\"no_memory\"}");
        WiFi.scanDelete();
        return;
    }

    int off = snprintf(json, jsonSize, "{\"scanning\":false,\"aps\":[");
    // 越界钳制：SSID 多/长时 off 会超缓冲，若不钳制，下次 jsonSize-off 变负、json+off 越界写穿内存
    if (off < 0) off = 0;
    else if (off >= (int)jsonSize) off = (int)jsonSize - 1;
    for (int i = 0; i < n; i++)
    {
        // SSID 内联转义：引号/反斜杠前加反斜杠，避免破坏 JSON（替代原 json_escape）
        String s = WiFi.SSID(i);
        const char *src = s.c_str();
        char esc[65];
        int e = 0;
        for (int j = 0; src[j] != '\0' && e < (int)sizeof(esc) - 2; j++)
        {
            unsigned char c = (unsigned char)src[j];
            if (c < 0x20 || c == 0x7F) c = '?';          // 控制字符会破坏 JSON
            else if (c == '"' || c == '\\') esc[e++] = '\\';
            esc[e++] = (char)c;
        }
        esc[e] = '\0';

        off += snprintf(json + off, jsonSize - off,
                        "%s{\"ssid\":\"%s\",\"rssi\":%d,\"enc\":%s}",
                        (i > 0 ? "," : ""),
                        esc,
                        WiFi.RSSI(i),
                        (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true"));
        if (off < 0) off = 0;
        else if (off >= (int)jsonSize) off = (int)jsonSize - 1;   // 每次追加后钳制，防下次越界
    }

    // 缓冲放不下结尾 "]}"（或最后一个对象被截断成半截）时，回退到最后一个完整对象，
    // 保证浏览器收到的始终是合法 JSON；否则截断的页面会 JSON.parse 失败、扫描列表空白。
    if (off > (int)jsonSize - 3)
    {
        // 从后往前找对象分隔符 ",{"，把它及其后的残缺内容整体丢掉
        int cut = -1;
        for (int k = off - 3; k >= 0; --k)   // 至少留 2 字节给 "]}"
        {
            if (json[k] == ',' && json[k + 1] == '{')
            {
                cut = k;
                break;
            }
        }
        off = (cut >= 0) ? cut : (int)strlen("{\"scanning\":false,\"aps\":[");
    }
    off += snprintf(json + off, jsonSize - off, "]}");
    if (off >= (int)jsonSize) off = (int)jsonSize - 1;
    g_web.send(200, "application/json", json);
    free(json);

    // 结果已经发给浏览器，释放 WiFi 驱动里保存的扫描结果，避免占用内存。
    WiFi.scanDelete();
}

/**
 * @brief 处理保存请求，写入 WiFi 配置到 NVS 并重启设备
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static void handle_save(void)
{
    String ssid  = g_web.arg("ssid");
    String pass  = g_web.arg("pass");

    if (ssid.length() == 0)
    {
        g_web.send(400, "text/html; charset=utf-8", "SSID 不能为空，<a href='/'>返回</a>");
        return;
    }
    if (ssid.length() >= WIFI_STORE_SSID_LEN)
    {
        g_web.send(400, "text/html; charset=utf-8", "SSID 太长（最多 32 字节），<a href='/'>返回</a>");
        return;
    }
    if (pass.length() >= WIFI_STORE_PASS_LEN)
    {
        g_web.send(400, "text/html; charset=utf-8", "密码太长（最多 64 字节），<a href='/'>返回</a>");
        return;
    }

    if (!wifi_save_cfg(ssid, pass))
    {
        // 保存失败不能提示成功，更不能重启，否则用户会误以为配网完成
        g_web.send(500, "text/html; charset=utf-8", "保存失败，请重试，<a href='/'>返回</a>");
        return;
    }

    g_web.send(200, "text/html; charset=utf-8", "已保存，设备即将重启并自动连接...");
    delay(1000);                     // 等响应发完再重启
    ESP.restart();
}

/**
 * @brief 未匹配路径统一重定向到主页
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static void handle_notfound(void)
{
    g_web.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    g_web.send(302, "text/plain", "");
}

// ---------- 后台推进 ----------

/**
 * @brief 后台 WiFi 连接推进：连上或超时后自动停止（由 Wifi_Tick 调用）
 */
static void wifiConnectTask(void)
{
    if (!g_connecting) return;

    if (WiFi.status() == WL_CONNECTED)
    {
        g_connecting = false;
        g_retry_armed = false;
        g_retry_delay = WIFI_RETRY_MIN_MS;
        IPAddress ip = WiFi.localIP();
        LOG_I("WiFi 已连接: %s, IP: %u.%u.%u.%u", g_ssid,
              (unsigned)ip[0], (unsigned)ip[1], (unsigned)ip[2], (unsigned)ip[3]);
        if (g_connect_hook != NULL) g_connect_hook();   // 通知应用层（提示音等策略在注册方）
        return;
    }
    if (millis() - g_connect_start > WIFI_CONNECT_TIMEOUT_MS)
    {
        g_connecting = false;
        LOG_W("WiFi 连接超时(%s)，稍后自动重试；也可长按按键进入配网模式", g_ssid);
        WiFi.disconnect();
        wifi_schedule_retry();
    }
}

/**
 * @brief 配网模式推进：处理 DNS 请求与网页请求
 * @details 不依赖 FreeRTOS，ESP8266 / ESP32 通用。
 *          注意：WebServer 发送大页面或遇到慢客户端时，本次调用可能变慢。
 */
static void wifiConfigTask(void)
{
    g_dns.processNextRequest();
    g_web.handleClient();
}

/**
 * @brief 配网模式超时：长时间无人配网时重启，避免设备永久停在 AP 模式
 */
static void wifiConfigTimeoutTask(void)
{
    if ((uint32_t)(millis() - g_config_start) < WIFI_CONFIG_TIMEOUT_MS) return;

    LOG_W("配网模式已持续 %u 分钟，重启恢复", (unsigned)(WIFI_CONFIG_TIMEOUT_MS / 60000UL));
    Serial.flush();
    ESP.restart();
}

/**
 * @brief 注册 STA 刚连上成功的钩子（一次性触发）
 * @param fn 钩子回调函数指针，传 NULL 清除注册
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
void Wifi_RegConnectHook(void (*fn)(void))
{
    g_connect_hook = fn;
}

/**
 * @brief 查询是否正在后台连接 WiFi（开机握手阶段）
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 * @return 正在连接返回 true，否则返回 false
 */
bool Wifi_IsConnecting(void)
{
    return g_connecting;
}

/**
 * @brief WiFi 后台推进：失联看门狗 + 连接超时检查 + 配网网页/DNS
 * @details 由外部每轮 loop 调用一次；各阶段内部自行判断是否需要执行。
 */
void Wifi_Tick(void)
{
    wifiWatchdogTask();                 // 常驻：掉线自愈

    if (g_connecting)
    {
        wifiConnectTask();              // 正在连接时才检查超时/成功
    }
    else if (wifiRetryDue())
    {
        LOG_I("WiFi 重连: %s", g_ssid);
        wifi_start_connect(g_ssid, g_pass);
    }

    if (g_config_mode)
    {
        wifiConfigTask();               // 配网模式时才处理网页/DNS
        wifiConfigTimeoutTask();
    }
}

// ---------- 对外接口 ----------

/**
 * @brief 进入 AP 配网模式，开启热点并启动 DNS 劫持与配网网页
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
void Wifi_StartConfigMode(void)
{
    if (g_config_mode) return;
    g_config_mode = true;
    g_config_start = millis();
    g_retry_armed = false;

    // 停掉正在进行的 STA 连接
    g_connecting = false;
    WiFi.disconnect();
    WiFi.mode(WIFI_AP);

    // 热点名/密码：ESP_ + 芯片ID后6位HEX（如 ESP_A1B2C3）。
    // ESP32 无 getChipId()，按 MAC 低 24 位派生（与 ESP8266 版语义一致）。
    char ap_name[16];
    char ap_pass[16];
    unsigned mac24 = (unsigned)((uint32_t)(ESP.getEfuseMac() & 0xFFFFFF));
    snprintf(ap_name, sizeof(ap_name), "ESP_%06X", mac24);
    snprintf(ap_pass, sizeof(ap_pass), "esp%06x", mac24);

    // 热点必须加密：否则同网段任何人都能打开配网页改写 WiFi 凭据
    if (!WiFi.softAP(ap_name, ap_pass))
    {
        LOG_E("启动配网热点失败");
        g_config_mode = false;
        WiFi.mode(WIFI_STA);
        return;
    }

    // DNS 劫持：所有域名都解析到本机，实现连上热点自动弹出浏览器
    g_dns.start(53, "*", WiFi.softAPIP());

    // 注册网页路由
    g_web.on("/", handle_root);
    g_web.on("/scan", handle_scan);
    g_web.on("/save", HTTP_POST, handle_save);   // 只用 POST，避免密码出现在 URL
    g_web.onNotFound(handle_notfound);
    g_web.begin();

    LOG_I("已进入配网模式: 热点 \"%s\"，密码 \"%s\"", ap_name, ap_pass);
    LOG_I("浏览器会自动打开；若未弹出请手动访问 %s", WiFi.softAPIP().toString().c_str());
}

/**
 * @brief 查询 STA 当前是否已连上 WiFi
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 * @return 已连上返回 true，否则返回 false
 */
bool wifi_is_connected(void)
{
    return (WiFi.status() == WL_CONNECTED);
}

/**
 * @brief 查询是否处于 AP 配网模式
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 * @return 处于配网模式返回 true，否则返回 false
 */
bool Wifi_IsConfigMode(void)
{
    return g_config_mode;
}

/**
 * @brief 读取当前配置的 WiFi 名称（由 wifi_store 加载后保存在本模块）
 * @return SSID 字符串；无配置时返回空串
 */
const char *Wifi_GetSsid(void)
{
    return g_ssid;
}

/**
 * @brief 读取当前配置的 WiFi 密码
 * @return 密码字符串；无配置时返回空串
 */
const char *Wifi_GetPassword(void)
{
    return g_pass;
}

/**
 * @brief WiFi 失联自愈看门狗：连续失联超过阈值自动重启，避免设备永久掉线
 * @details 仅在"有已保存 WiFi 且未处于配网/连接中"时计时；配网模式、连接中、已连上都会清零计时。
 *          掉线后先由 SDK 的 setAutoReconnect 自动重连，若长时间仍未恢复（网络长期中断等），
 *          重启设备重新走一遍连接流程，保证能自愈。
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
static void wifiWatchdogTask(void)
{
    if (g_config_mode || g_connecting) { g_lost_since = 0; return; }  // 配网/连接中不参与计时
    if (wifi_is_connected())           { g_lost_since = 0; return; }  // 已连上：清零

    if (g_lost_since == 0)
        g_lost_since = millis();                                       // 开始计时
    else if ((uint32_t)(millis() - g_lost_since) >= WIFI_LOST_REBOOT_MS)
    {
        LOG_E("WiFi 连续失联 %u 秒，重启自愈", (unsigned)(WIFI_LOST_REBOOT_MS / 1000));
        ESP.restart();
    }
}

/**
 * @brief 初始化 WiFi，读取已保存配置自动连接，无记录则进入配网模式
 * @author cry
 * @date 2023-12-10
 * @version 1.0
 */
void Wifi_Init(void)
{
    if (wifi_load_cfg())
    {
        LOG_I("读取到已保存的 WiFi: %s", g_ssid);
        wifi_start_connect(g_ssid, g_pass);
    }
    else
    {
        LOG_I("没有已保存的 WiFi，自动进入配网模式");
        Wifi_StartConfigMode();
    }
}
