/**
 * @file loop_sched.cpp
 * @brief 主循环回调调度器实现（值班表 + 注册/注销 + 单轮执行）
 * @details
 *   从 Blink.ino 中抽取出来，作为独立库使用。
 *   表格容量由 LOOP_FUNC_SIZE 决定（默认 16），可通过编译宏覆盖。
 */

#include "loop_sched.h"

#include <Arduino.h>
#include <string.h>

/* ==================== 内部状态 ==================== */
static LoopFunc_t loopFunc[LOOP_FUNC_SIZE];
static int registeredCount = 0;

#if LOOP_SCHED_PROFILE
static uint32_t g_profileMaxUs[LOOP_FUNC_SIZE];   // 每个格子的单次最大耗时（us）
#endif

/**
 * @brief 安全复制字符串：保证目标缓冲区以 '\0' 结尾且不越界
 */
static void safeStrCopy(char *dest, const char *src, size_t destSize)
{
    if (destSize == 0) return;
    strncpy(dest, src, destSize - 1);
    dest[destSize - 1] = '\0';
}

void mainInit(void)
{
    memset(loopFunc, 0, sizeof(loopFunc));
    registeredCount = 0;
#if LOOP_SCHED_PROFILE
    memset(g_profileMaxUs, 0, sizeof(g_profileMaxUs));
#endif
}

CbResult_t registerLoopCallBack(LoopFunc_t loopF)
{
    if (loopF.LoopCallBack == NULL) {
        return CB_ERR_INVALID;
    }

    if (registeredCount >= LOOP_FUNC_SIZE) {
        return CB_ERR_FULL;
    }

    /* 函数指针和名字都相同才算重复 */
    for (int i = 0; i < LOOP_FUNC_SIZE; ++i) {
        if (loopFunc[i].LoopCallBack != NULL &&
            loopFunc[i].LoopCallBack == loopF.LoopCallBack &&
            strcmp(loopFunc[i].funcName, loopF.funcName) == 0) {
            return CB_ERR_DUPLICATE;
        }
    }

    /* 找第一个空格子登记 */
    for (int i = 0; i < LOOP_FUNC_SIZE; ++i) {
        if (loopFunc[i].LoopCallBack == NULL) {
            loopFunc[i].LoopCallBack = loopF.LoopCallBack;
            safeStrCopy(loopFunc[i].funcName, loopF.funcName,
                        sizeof(loopFunc[i].funcName));
#if LOOP_SCHED_PROFILE
            g_profileMaxUs[i] = 0;
#endif
            registeredCount++;
            return CB_OK;
        }
    }

    return CB_ERR_FULL;
}

CbResult_t unRegisterLoopCallBack(const char *funcName)
{
    if (funcName == NULL) {
        return CB_ERR_INVALID;
    }

    for (int i = 0; i < LOOP_FUNC_SIZE; ++i) {
        if (loopFunc[i].LoopCallBack != NULL &&
            strcmp(loopFunc[i].funcName, funcName) == 0) {
            loopFunc[i].LoopCallBack = NULL;
            loopFunc[i].funcName[0] = '\0';
#if LOOP_SCHED_PROFILE
            g_profileMaxUs[i] = 0;
#endif
            registeredCount--;
            return CB_OK;
        }
    }

    return CB_ERR_NOT_FOUND;
}

void loopSchedRun(void)
{
    for (int i = 0; i < LOOP_FUNC_SIZE; ++i) {
        if (loopFunc[i].LoopCallBack != NULL) {
#if LOOP_SCHED_PROFILE
            uint32_t t0 = micros();
            loopFunc[i].LoopCallBack();
            uint32_t dt = micros() - t0;
            if (dt > g_profileMaxUs[i]) g_profileMaxUs[i] = dt;
#else
            loopFunc[i].LoopCallBack();
#endif
        }
    }

    /* 每轮结束让出 CPU：默认 sleep 1ms，避免 loop 全速空转 */
#if LOOP_SCHED_IDLE_MS > 0
    delay(LOOP_SCHED_IDLE_MS);
#else
    yield();
#endif
}

#if LOOP_SCHED_PROFILE
void loopSchedDumpProfile(Print &out)
{
    out.println("[profile] task max time (us):");
    for (int i = 0; i < LOOP_FUNC_SIZE; ++i) {
        if (loopFunc[i].LoopCallBack == NULL) continue;
        out.print("  ");
        out.print(loopFunc[i].funcName);
        out.print(" = ");
        out.println(g_profileMaxUs[i]);
    }
}
#endif
