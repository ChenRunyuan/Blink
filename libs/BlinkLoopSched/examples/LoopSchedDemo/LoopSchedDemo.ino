/**
 * @file LoopSchedDemo.ino
 * @brief BlinkLoopSched 使用示例：注册两个任务，每轮 loop 依次执行
 */

#include <loop_sched.h>

static uint32_t s_lastMs = 0;

// 每 500ms 执行一次（调度器不负责定时，任务自己用 millis 判断）
static void taskSlow(void)
{
    if (millis() - s_lastMs < 500) return;
    s_lastMs = millis();
    Serial.println("[taskSlow] 500ms 到了");
}

// 每轮都执行的任务（实际项目中要保持短小、非阻塞）
static void taskFast(void)
{
    // 留空即可
}

void setup()
{
    Serial.begin(115200);
    delay(200);

    mainInit();                                // 清空值班表

    LoopFunc_t a = { taskSlow, "taskSlow" };   // 函数指针 + 任务名
    LoopFunc_t b = { taskFast, "taskFast" };

    if (registerLoopCallBack(a) != CB_OK) Serial.println("taskSlow 注册失败");
    if (registerLoopCallBack(b) != CB_OK) Serial.println("taskFast 注册失败");

    // 按名字注销：unRegisterLoopCallBack("taskFast");
}

void loop()
{
    loopSchedRun();                            // 执行一轮任务表
}
