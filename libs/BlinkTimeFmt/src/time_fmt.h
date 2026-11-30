/**
 * @file time_fmt.h
 * @brief 运行时间格式化工具（与业务模块解耦）
 * @details
 *   本模块只负责两件事：
 *     1) 启动 SNTP 对时（UTC+8），为“超过 31 天”的月份换算提供当前日期；
 *     2) 把运行秒数格式化成 月/天/小时/分钟/秒 的人类可读字符串。
 *
 *   不依赖 led/key/buzzer/Blinker 等业务模块，可单独复用到其他项目。
 *   网络是否可用通过 TimeFmtNetworkReadyFn 由调用方注入，不依赖具体 WiFi 模块。
 */

#ifndef __TIME_FMT_H__
#define __TIME_FMT_H__

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 网络是否可用的查询函数（由调用方注入，避免依赖具体 WiFi 模块） */
typedef bool (*TimeFmtNetworkReadyFn)(void);

/**
 * @brief 初始化时间服务：启动 SNTP（UTC+8）
 * @param network_ready 网络状态查询函数；传 NULL 表示不做联网对时
 * @details 不阻塞；网络未连接时由后续 format 调用按需重试。
 */
void TimeFmt_Init(TimeFmtNetworkReadyFn network_ready);

/**
 * @brief 把运行秒数格式化成人类可读字符串
 * @param totalSec 运行总秒数
 * @param out 输出缓冲区
 * @param outLen 缓冲区长度
 * @details
 *   优先级：月 > 天 > 小时 > 分钟，只显示最高层级和下一级：
 *     - 超过 31 天：X 个月 Y 天（需要有效 NTP 时间）；
 *     - 超过 24 小时：X 天 Y 小时；
 *     - 超过 60 分钟：X 小时 Y 分钟；
 *     - 否则：X 分钟 Y 秒 / X 秒。
 *   NTP 不可用时不会编造月份，降级为“X 天 Y 小时（NTP 未同步）”。
 */
void TimeFmt_FormatUptime(unsigned long totalSec, char *out, size_t outLen);

#ifdef __cplusplus
}
#endif

#endif /* __TIME_FMT_H__ */
