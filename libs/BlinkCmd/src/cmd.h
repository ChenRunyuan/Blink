/**
 * @file cmd.h
 * @brief 串口命令解析与分发模块（与具体业务解耦）
 * @details
 *   本模块只认“命令行文本”，不认任何业务含义：
 *     Parse    把一行原始文本去空白、拆成「命令名 + 参数」；
 *     Register 各业务模块在初始化时注册自己的命令与处理函数；
 *     Dispatch uart 收到完整一行后调用，本模块查表并调用对应处理函数。
 *
 *   命令格式：  <命令名>[,参数]
 *     - 命令名与参数之间用逗号或空格分隔，两侧空白自动忽略；
 *     - 命令名比较不区分大小写，内部统一按大写匹配；
 *     - 参数由各处理函数自行解释（例如 out_ctrl 把参数当毫秒数）。
 *
 *   新增一条串口命令只需在自己模块里调用一次 Cmd_Register，
 *   不需要改动本模块，也不需要改动 uart 模块。
 *   内置 help 命令：列出全部已注册命令及其说明。
 *   未注册的命令打印“未知指令”提示。
 *
 *   运行期输出统一避开 Serial.printf（见 Log.cpp 说明）。
 */

#ifndef __CMD_H__
#define __CMD_H__

#include "blink_config.h"

// ---- 容量配置（编译期可覆盖）----
#ifndef CMD_NAME_MAX
#define CMD_NAME_MAX   16      // 命令名最大长度（含结尾 '\0'）
#endif
#ifndef CMD_ARG_MAX
#define CMD_ARG_MAX    104     // 参数最大长度（含结尾 '\0'）：容纳 SSID + 逗号 + 密码
#endif
#ifndef CMD_REG_MAX
#define CMD_REG_MAX    12      // 最多可注册的命令条数
#endif

/* ==================== 类型定义 ==================== */

/**
 * @brief 一条已解析的命令行
 * @details name 已去空白并统一转为大写；arg 为第一个分隔符之后的全部内容。
 */
typedef struct
{
    char name[CMD_NAME_MAX];   // 命令名（大写，已去空白）
    char arg[CMD_ARG_MAX];     // 参数（可为空串）
    bool hasArg;               // 是否携带参数
} CmdLine_t;

/**
 * @brief 命令处理函数原型
 * @param cmd 已解析的命令行（name 大写，arg 原样）
 * @return 已处理返回 true；参数不合法等未处理返回 false
 */
typedef bool (*CmdHandler_t)(const CmdLine_t *cmd);

/* ==================== 接口 ==================== */

bool Cmd_Register(const char *name, CmdHandler_t handler, const char *desc); // 注册一条命令；表满/参数无效返回 false
void Cmd_Reset(void);                          // 清空注册表（重初始化用）
bool Cmd_Parse(const char *line, CmdLine_t *out); // 解析一行文本；空行/无效返回 false
void Cmd_Dispatch(const char *line);           // 解析并分发一行命令（uart 模块调用）
bool Cmd_NameEq(const char *a, const char *b); // 忽略大小写的命令名比较

#endif //__CMD_H__
