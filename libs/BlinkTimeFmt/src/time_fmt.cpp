/**
 * @file time_fmt.cpp
 * @brief 运行时间格式化工具实现（月/天/小时/分钟/秒）
 * @details
 *   月份换算需要“当前 UTC+8 日期”来反推开机日期，因此本模块会启动 SNTP。
 *   如果 NTP 不可用，不会猜测月份，而是降级为“X 天 Y 小时（NTP 未同步）”。
 *
 *   本文件不依赖 FreeRTOS，ESP8266/ESP32 通用。
 */

#include <Arduino.h>
#include <time.h>
#include <stdio.h>

#include "time_fmt.h"

static bool     s_time_sync_started = false;   // 是否已经启动过 SNTP
static unsigned long s_time_sync_last_ms = 0;  // 上次启动 SNTP 的时刻，避免频繁重启
static TimeFmtNetworkReadyFn s_network_ready = NULL; // 由调用方注入的网络状态查询函数

/**
 * @brief 启动/重启 SNTP 对时（UTC+8）
 * @details
 *   30 秒内不重复启动。NTP 只用于校准“当前日期”，
 *   运行时长本身仍以 millis() 为准。
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static void time_sync_start(void)
{
    if (s_time_sync_started && (millis() - s_time_sync_last_ms) < 30000UL)
    {
        return;
    }

    s_time_sync_started = true;
    s_time_sync_last_ms = millis();

    // UTC+8（中国标准时间，无夏令时）。服务器不可达时不会卡死，只是时间保持无效。
    configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org");
}

/**
 * @brief 获取当前 UTC+8 标准时间
 * @param now_tm 输出：UTC+8 的日期时间
 * @param now_epoch 输出：当前 Unix 时间戳
 * @return 拿到有效时间返回 true；网络未连通/对时失败返回 false
 * @details
 *   1. 先看系统时间是否已经有效（可能由其他模块对时）；
 *   2. 如果无效且 WiFi 已连接，启动 SNTP 并最多等待约 2 秒；
 *   3. 通过“时间戳 + 8 小时”再 gmtime_r，得到 UTC+8 日历时间，
 *      不依赖开发板的 TZ 环境变量，ESP8266/ESP32 行为一致。
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static bool get_utc8_now(struct tm *now_tm, time_t *now_epoch)
{
    const time_t VALID_TIME = (time_t)1600000000;   // 2020-09-13，早于此视为未对时

    time_t now = time(nullptr);
    if (now < VALID_TIME)
    {
        if (s_network_ready == NULL || !s_network_ready())
        {
            return false;   // 没有网络就不空等
        }

        // 只触发/重启对时，不阻塞主循环；本次若仍未就绪，调用方按“未同步”降级显示
        time_sync_start();
        now = time(nullptr);
    }

    if (now < VALID_TIME)
    {
        return false;
    }

    time_t local = now + (time_t)(8 * 3600);   // 手动转换为 UTC+8
    if (gmtime_r(&local, now_tm) == NULL)
    {
        return false;
    }

    *now_epoch = now;
    return true;
}

/**
 * @brief 判断闰年
 * @param year 完整年份，例如 2026
 * @return 闰年返回 true
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static bool is_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

/**
 * @brief 返回某年某月的实际天数
 * @param year 完整年份
 * @param month 月份 1~12
 * @return 该月天数（2 月会区分 28/29 天）
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static int days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (month < 1 || month > 12) return 30;
    if (month == 2 && is_leap_year(year)) return 29;
    return days[month - 1];
}

/**
 * @brief 公历日期转儒略日数（只用于求两个日期相差多少天）
 * @param year 完整年份
 * @param month 月份 1~12
 * @param day 日
 * @return 儒略日数
 * @details 用整数算法，不依赖 timegm()/mktime()，避免不同平台的时区差异。
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
static long civil_to_jdn(int year, int month, int day)
{
    int a  = (14 - month) / 12;
    int y  = year + 4800 - a;
    int m  = month + 12 * a - 3;
    return day + (153 * m + 2) / 5 + 365L * y + y / 4 - y / 100 + y / 400 - 32045;
}

/**
 * @brief 初始化时间服务：启动 SNTP（UTC+8）
 * @param network_ready 网络状态查询函数
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
void TimeFmt_Init(TimeFmtNetworkReadyFn network_ready)
{
    s_network_ready = network_ready;
    time_sync_start();
}

/**
 * @brief 把“运行秒数”格式化成人类可读的时间
 * @param totalSec 运行总秒数
 * @param out 输出缓冲区
 * @param outLen 缓冲区长度
 * @details
 *   优先级：月 > 天 > 小时 > 分钟，只显示最高层级和下一级：
 *     - 超过 31 天：X 个月 Y 天（Y 按真实日历月份计算，需 NTP 校准当前日期）；
 *     - 超过 24 小时：X 天 Y 小时；
 *     - 超过 60 分钟：X 小时 Y 分钟；
 *     - 否则：X 分钟 Y 秒 / X 秒。
 *   月份换算以“当前 UTC+8 日期 - 运行时长”得到开机日期，再逐月比较真实月份天数；
 *   2 月会自动区分 28/29 天，30/31 天的月份也不会混用。
 *   如果 NTP 不可用，无法知道当前日期，则降级为“X 天 Y 小时（NTP 未同步）”，
 *   不编造月份，避免显示错误结果。
 * @author cry
 * @date 2026-11-30
 * @version 1.0
 */
void TimeFmt_FormatUptime(unsigned long totalSec, char *out, size_t outLen)
{
    if (out == NULL || outLen == 0) return;

    const unsigned long MINUTE = 60UL;
    const unsigned long HOUR   = 60UL * MINUTE;
    const unsigned long DAY    = 24UL * HOUR;
    const unsigned long MONTH_EDGE = 31UL * DAY;   // 超过 31 天才进入“月”层级

    if (totalSec > MONTH_EDGE)
    {
        struct tm now_tm;
        time_t now_epoch;

        if (get_utc8_now(&now_tm, &now_epoch))
        {
            // 开机时刻 = 当前时刻 - 运行时长；再转成 UTC+8 日历时间
            time_t boot_epoch = now_epoch - (time_t)totalSec;
            time_t boot_local = boot_epoch + (time_t)(8 * 3600);
            struct tm boot_tm;

            if (gmtime_r(&boot_local, &boot_tm) != NULL)
            {
                int by = boot_tm.tm_year + 1900;
                int bm = boot_tm.tm_mon + 1;
                int bd = boot_tm.tm_mday;

                int ny = now_tm.tm_year + 1900;
                int nm = now_tm.tm_mon + 1;
                int nd = now_tm.tm_mday;

                long boot_jdn = civil_to_jdn(by, bm, bd);
                long now_jdn  = civil_to_jdn(ny, nm, nd);

                // 如果当前时刻还没到开机时刻的“钟点”，说明最后这一天不算完整一天。
                int boot_sec_of_day = boot_tm.tm_hour * 3600 + boot_tm.tm_min * 60 + boot_tm.tm_sec;
                int now_sec_of_day  = now_tm.tm_hour * 3600 + now_tm.tm_min * 60 + now_tm.tm_sec;
                long compare_jdn = now_jdn;
                if (now_sec_of_day < boot_sec_of_day)
                {
                    compare_jdn--;
                }

                if (compare_jdn >= boot_jdn)
                {
                    int months = 0;
                    int cy = by, cm = bm, cd = bd;

                    // 逐月尝试：每次都从“开机日”加 N 个月，而不是从上一次结果递推，
                    // 这样 1 月 31 日 -> 2 月 28 日 -> 3 月 31 日 不会被永久截断成 28 日。
                    for (int n = 1; n <= 1200; ++n)
                    {
                        int ty = by;
                        int tm = bm + n;
                        ty += (tm - 1) / 12;
                        tm = (tm - 1) % 12 + 1;

                        int td = bd;
                        int dim = days_in_month(ty, tm);
                        if (td > dim) td = dim;   // 例如 1 月 31 日加 1 个月落到 2 月 28/29 日

                        long candidate = civil_to_jdn(ty, tm, td);
                        if (candidate <= compare_jdn)
                        {
                            months = n;
                            cy = ty;
                            cm = tm;
                            cd = td;
                        }
                        else
                        {
                            break;
                        }
                    }

                    if (months > 0)
                    {
                        long remDays = compare_jdn - civil_to_jdn(cy, cm, cd);
                        snprintf(out, outLen, "%d 个月 %ld 天", months, remDays);
                        return;
                    }
                }
            }
        }

        // 没有有效网络时间：不猜月份，按天显示并明确标注。
        unsigned long days  = totalSec / DAY;
        unsigned long hours = (totalSec % DAY) / HOUR;
        snprintf(out, outLen, "%lu 天 %lu 小时（NTP 未同步）", days, hours);
        return;
    }

    if (totalSec >= DAY)
    {
        unsigned long days  = totalSec / DAY;
        unsigned long hours = (totalSec % DAY) / HOUR;
        snprintf(out, outLen, "%lu 天 %lu 小时", days, hours);
    }
    else if (totalSec >= HOUR)
    {
        unsigned long hours   = totalSec / HOUR;
        unsigned long minutes = (totalSec % HOUR) / MINUTE;
        snprintf(out, outLen, "%lu 小时 %lu 分钟", hours, minutes);
    }
    else if (totalSec >= MINUTE)
    {
        unsigned long minutes = totalSec / MINUTE;
        unsigned long seconds = totalSec % MINUTE;
        snprintf(out, outLen, "%lu 分钟 %lu 秒", minutes, seconds);
    }
    else
    {
        snprintf(out, outLen, "%lu 秒", totalSec);
    }
}
