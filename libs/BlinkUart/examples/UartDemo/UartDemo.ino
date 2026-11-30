/**
 * @file UartDemo.ino
 * @brief BlinkUart + BlinkCmd 使用示例：串口输入一行命令，自动解析分发
 * @details 打开串口监视器（115200，NL/CR 结尾），输入 HELLO 回车即可。
 *          uart 不直接依赖 cmd，由应用层把 Cmd_Dispatch 注入进去。
 */

#include <uart.h>
#include <cmd.h>

static bool onHello(const CmdLine_t *cmd)
{
    (void)cmd;
    Serial.println("HELLO!");
    return true;
}

void setup()
{
    UART_Init(115200);               // 初始化串口
    UART_SetLineHandler(Cmd_Dispatch); // 注入命令分发器
    Cmd_Register("HELLO", onHello, "HELLO -> 打印问候");
}

void loop()
{
    UART_Tick();                     // 串口逐行接收
}
