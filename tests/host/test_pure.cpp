/**
 * @file test_pure.cpp
 * @brief 主机侧单元测试：命令解析/注册表 + 运行时间格式化（无需硬件）
 * @details 运行：powershell -ExecutionPolicy Bypass -File tools\test.ps1
 */
#include <cstdio>
#include <cstring>

#include "cmd.h"
#include "time_fmt.h"

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
            ++g_failures;                                                  \
        }                                                                  \
    } while (0)

static bool noop_handler(const CmdLine_t *cmd)
{
    (void)cmd;
    return true;
}

static void test_cmd_parse(void)
{
    CmdLine_t c;

    CHECK(Cmd_Parse("status", &c));
    CHECK(std::strcmp(c.name, "STATUS") == 0);
    CHECK(!c.hasArg);

    CHECK(Cmd_Parse("  led , on  ", &c));
    CHECK(std::strcmp(c.name, "LED") == 0);
    CHECK(std::strcmp(c.arg, "on") == 0);
    CHECK(c.hasArg);

    CHECK(Cmd_Parse("wifiset,My WiFi,12345678", &c));
    CHECK(std::strcmp(c.name, "WIFISET") == 0);
    CHECK(std::strcmp(c.arg, "My WiFi,12345678") == 0);

    CHECK(!Cmd_Parse("   ", &c));
    CHECK(!Cmd_Parse(nullptr, &c));
    CHECK(!Cmd_Parse("status", nullptr));
}

static void test_cmd_nameeq(void)
{
    CHECK(Cmd_NameEq("On", "oN"));
    CHECK(Cmd_NameEq("toggle", "TOGGLE"));
    CHECK(!Cmd_NameEq("on", "off"));
    CHECK(!Cmd_NameEq(nullptr, "on"));
}

static void test_cmd_register(void)
{
    Cmd_Reset();

    for (int i = 0; i < CMD_REG_MAX; ++i) {
        char name[8];
        std::snprintf(name, sizeof(name), "c%d", i);
        CHECK(Cmd_Register(name, noop_handler, "test"));
    }

    // 表满后必须明确失败，不能再静默丢弃
    CHECK(!Cmd_Register("overflow", noop_handler, "test"));
    // 同名覆盖仍然成功，且不会占用新槽位
    CHECK(Cmd_Register("C0", noop_handler, "overwrite"));
}

static void test_time_fmt(void)
{
    char buf[64];

    TimeFmt_Init(nullptr);   // 不注入网络状态：>31 天时走降级分支

    TimeFmt_FormatUptime(0, buf, sizeof(buf));
    CHECK(std::strcmp(buf, "0 秒") == 0);
    TimeFmt_FormatUptime(59, buf, sizeof(buf));
    CHECK(std::strcmp(buf, "59 秒") == 0);
    TimeFmt_FormatUptime(60, buf, sizeof(buf));
    CHECK(std::strcmp(buf, "1 分钟 0 秒") == 0);
    TimeFmt_FormatUptime(3600, buf, sizeof(buf));
    CHECK(std::strcmp(buf, "1 小时 0 分钟") == 0);
    TimeFmt_FormatUptime(86400, buf, sizeof(buf));
    CHECK(std::strcmp(buf, "1 天 0 小时") == 0);
    TimeFmt_FormatUptime(90061, buf, sizeof(buf));
    CHECK(std::strcmp(buf, "1 天 1 小时") == 0);

    // 超过 31 天：主机系统时间有效时会走“X 个月 Y 天”，无效时才降级为 NTP 未同步
    const unsigned long DAY = 24UL * 3600UL;
    TimeFmt_FormatUptime(32UL * DAY, buf, sizeof(buf));
    CHECK(std::strlen(buf) > 0);
    CHECK(std::strstr(buf, "天") != nullptr);

    // 非法输出缓冲不应崩溃
    TimeFmt_FormatUptime(10, nullptr, 0);
}

int main(void)
{
    test_cmd_parse();
    test_cmd_nameeq();
    test_cmd_register();
    test_time_fmt();

    if (g_failures == 0) {
        std::printf("ALL TESTS PASSED\n");
        return 0;
    }

    std::printf("%d TEST(S) FAILED\n", g_failures);
    return 1;
}
