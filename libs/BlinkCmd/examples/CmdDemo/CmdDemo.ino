/**
 * @file CmdDemo.ino
 * @brief BlinkCmd 使用示例：注册一条 PING 命令并直接分发
 */

#include <cmd.h>

static bool onPing(const CmdLine_t *cmd)
{
    Serial.print("PONG");
    if (cmd->hasArg) {
        Serial.print(" arg=");
        Serial.print(cmd->arg);
    }
    Serial.println();
    return true;
}

void setup()
{
    Serial.begin(115200);
    delay(200);

    Cmd_Register("PING", onPing, "PING[,参数] -> 回复 PONG");

    Cmd_Dispatch("ping");          // 命令名不区分大小写
    Cmd_Dispatch("PING,hello");    // 带参数
    Cmd_Dispatch("help");          // 内置帮助：列出全部命令
}

void loop()
{
}
