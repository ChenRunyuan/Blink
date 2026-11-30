/**
 * @file cmd.cpp
 * @brief 串口命令解析与分发模块实现
 * @details
 *   注册表 + 分发的极简实现：业务模块 Cmd_Register 自己的命令，
 *   uart 收到一行就 Cmd_Dispatch，本模块负责解析、查表、调用。
 *   本文件不含任何业务逻辑（不知道 LEFT 是干什么的），只处理文本。
 *
 *   输出全部走 Serial.print/println（避开 Print::printf，见 Log.cpp 说明）。
 */

#include "cmd.h"

/* ==================== 内部类型 ==================== */
typedef struct
{
    char         name[CMD_NAME_MAX];  // 已转大写
    CmdHandler_t handler;
    const char  *desc;                // help 列表里的一行说明（可为 NULL）
} CmdEntry_t;

/* ==================== 内部状态 ==================== */
static CmdEntry_t g_reg[CMD_REG_MAX];
static size_t     g_reg_num = 0;

/* ==================== 内部工具 ==================== */
/**
 * @brief 单个字符转大写（仅处理 ASCII 字母）
 */
static char to_upper_ch(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

/**
 * @brief 忽略大小写的字符串相等判断
 */
bool Cmd_NameEq(const char *a, const char *b)
{
    if (a == NULL || b == NULL) return false;

    while (*a != '\0' && *b != '\0')
    {
        if (to_upper_ch(*a) != to_upper_ch(*b)) return false;
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

/**
 * @brief 以全小写输出一段字符串（help 列表里命令名统一小写，更易读）
 */
static void print_lower(const char *s)
{
    while (s != NULL && *s != '\0')
    {
        char c = *s++;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        Serial.print(c);
    }
}

/**
 * @brief 补齐空格，使各列对齐
 * @param printed 当前行已打印的字符数
 * @param width   目标列宽
 */
static void pad_to(size_t printed, size_t width)
{
    while (printed < width) { Serial.print(' '); printed++; }
}

/**
 * @brief 打印 help 列表（内置命令）
 */
static void cmd_show_help(void)
{
    Serial.println("=== 指令列表 ===");
    Serial.println("格式: <命令>[,参数]   不区分大小写，逗号或空格分隔");

    Serial.print("  help");
    pad_to(6, 22);
    Serial.println("查看指令列表");

    for (size_t i = 0; i < g_reg_num; i++)
    {
        Serial.print("  ");
        print_lower(g_reg[i].name);
        pad_to(2 + strlen(g_reg[i].name), 22);

        if (g_reg[i].desc != NULL) Serial.print(g_reg[i].desc);
        Serial.println();
    }
}

/* ==================== 接口实现 ==================== */
/**
 * @brief 清空注册表（重初始化时用；正常流程用不到）
 */
void Cmd_Reset(void)
{
    memset(g_reg, 0, sizeof(g_reg));
    g_reg_num = 0;
}

/**
 * @brief 注册一条命令
 * @param name    命令名（不区分大小写，内部存为大写）
 * @param handler 处理函数
 * @param desc    help 列表里显示的说明，可为 NULL
 * @details 同名重复注册视为覆盖，保证重复 Init 不会撑爆注册表。
 */
bool Cmd_Register(const char *name, CmdHandler_t handler, const char *desc)
{
    if (name == NULL || handler == NULL) return false;
    if (strlen(name) >= CMD_NAME_MAX)   return false;

    // 同名则覆盖，保持幂等
    for (size_t i = 0; i < g_reg_num; i++)
    {
        if (Cmd_NameEq(g_reg[i].name, name))
        {
            g_reg[i].handler = handler;
            g_reg[i].desc    = desc;
            return true;
        }
    }

    if (g_reg_num >= CMD_REG_MAX) return false;

    CmdEntry_t *e = &g_reg[g_reg_num++];
    size_t k = 0;
    while (name[k] != '\0' && k < CMD_NAME_MAX - 1)
    {
        e->name[k] = to_upper_ch(name[k]);
        k++;
    }
    e->name[k]  = '\0';
    e->handler  = handler;
    e->desc     = desc;
    return true;
}

/**
 * @brief 解析一行文本为「命令名 + 参数」
 * @param line 原始一行（可含首尾空白，不含换行也可）
 * @param out  解析结果（name 已转大写、已去空白；arg 原样保留大小写）
 * @return 解析出非空命令名返回 true；空行返回 false
 * @details 命令名以第一个 ',' 或空白结束；其后的内容全部作为参数（尾部空白去掉）。
 */
bool Cmd_Parse(const char *line, CmdLine_t *out)
{
    if (line == NULL || out == NULL) return false;

    memset(out, 0, sizeof(*out));

    // ---- 跳过前导空白 ----
    const char *p = line;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p == '\0') return false;

    // ---- 命令名：到 ',' 或空白为止 ----
    size_t n = 0;
    while (*p != '\0' && *p != ',' && *p != ' ' && *p != '\t')
    {
        if (n < CMD_NAME_MAX - 1) out->name[n++] = to_upper_ch(*p);
        p++;
    }
    out->name[n] = '\0';
    if (n == 0) return false;

    // ---- 跳过空白与用作分隔的逗号 ----
    while (*p == ' ' || *p == '\t') p++;
    if (*p == ',')
    {
        p++;
        while (*p == ' ' || *p == '\t') p++;
    }

    // ---- 参数：到行尾为止 ----
    n = 0;
    while (*p != '\0' && *p != '\r' && *p != '\n')
    {
        if (n < CMD_ARG_MAX - 1) out->arg[n++] = *p;
        p++;
    }
    while (n > 0 && (out->arg[n - 1] == ' ' || out->arg[n - 1] == '\t')) n--;  // 去尾部空白
    out->arg[n] = '\0';
    out->hasArg = (n > 0);

    return true;
}

/**
 * @brief 解析并分发一行命令
 * @param line 原始一行文本
 * @details 内置 help 优先；其余按注册表匹配，命中即调用处理函数；
 *          未命中打印“未知指令”提示。
 */
void Cmd_Dispatch(const char *line)
{
    CmdLine_t c;
    if (!Cmd_Parse(line, &c)) return;

    // ---- 内置 help ----
    if (Cmd_NameEq(c.name, "HELP"))
    {
        cmd_show_help();
        return;
    }

    // ---- 注册表匹配 ----
    for (size_t i = 0; i < g_reg_num; i++)
    {
        if (Cmd_NameEq(c.name, g_reg[i].name))
        {
            g_reg[i].handler(&c);
            return;
        }
    }

    Serial.print("未知指令: ");
    Serial.print(c.name);
    Serial.println(" （输入 help 查看）");
}
