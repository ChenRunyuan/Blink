/**
 * @file led.cpp
 * @brief LED 驱动实现（多实例句柄版，只负责灯效节奏，不判断业务状态）
 * @details
 *   每个 LedHandle 保存一路 LED 的全部状态，因此同一份代码可以同时驱动多路 LED。
 *   本文件提供通用灯效模式，由应用层根据业务状态调用 Led_SetPattern。
 *
 *   ==== 解耦约定 ====
 *   不依赖 loop_sched：灯效推进由外部每轮 loop 调用 Led_Tick(&led)；
 *   不依赖 Log/Serial：需要日志时通过 Led_SetEventHook(&led, hook) 注入回调。
 */

#include "led.h"

#include <math.h>
#include <string.h>

#define LED_PWM_MAX          255
#define LED_BREATH_STEP_MS   15
#define LED_BREATH_STEP_PHASE 0.04f

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* ==================== 节奏表（单位 ms，奇偶步进自动对应 亮/灭） ==================== */
/* 自检：亮100/灭100 ×3 + 亮500/灭500 */
static const uint16_t PAT_BOOT[] = {
    100, 100, 100, 100, 100, 100, 500, 500
};
/* 配网：亮120/灭120 ×2 + 长灭1200 */
static const uint16_t PAT_CONFIG[] = {
    120, 120, 120, 1200
};
/* WiFi 连接中：亮500/灭500 */
static const uint16_t PAT_CONNECTING[] = {
    500, 500
};
/* WiFi 连接失败：亮120/灭120 ×4 + 长灭1000 */
static const uint16_t PAT_FAILED[] = {
    120, 120, 120, 120, 120, 120, 120, 1000
};
/* WiFi 已连、云端未连：亮250/灭250 */
static const uint16_t PAT_CLOUD_WAIT[] = {
    250, 250
};

/** @brief 触发事件回调（未注册时静默） */
static void led_emit(LedHandle *led, LedEvent_t event)
{
    if (led != NULL && led->event_hook != NULL) led->event_hook(event);
}

/**
 * @brief 写 LED 占空比，并记录当前逻辑亮度
 * @param v 0=灭，255=全亮（逻辑亮度，与硬件极性无关）
 * @note 统一走 analogWrite，避免 digitalWrite 与 LEDC 混用导致引脚仍被 PWM 占用。
 *       低电平点亮的 LED 在此换算成反相占空比。
 */
static void led_write(LedHandle *led, uint8_t v)
{
    if (led == NULL) return;

    led->level = v;
    analogWrite(led->pin, led->active_high ? v : (uint8_t)(LED_PWM_MAX - v));
}

/**
 * @brief 启动一条节奏表
 * @param pat 节奏表（从“亮”开始，奇偶交替）
 * @param len 步数
 * @param loop true=循环，false=执行一次后停止
 * @param now 当前 millis()
 */
static void pattern_start(LedHandle *led, const uint16_t *pat, uint8_t len,
                          bool loop, uint32_t now)
{
    led->pat              = pat;
    led->pat_len          = len;
    led->pat_loop         = loop;
    led->pat_step         = 0;
    led->pat_step_start_ms = now;
    led_write(led, LED_PWM_MAX);
}

/**
 * @brief 推进节奏表一步
 * @return true=非循环节奏已执行完毕
 */
static bool pattern_step(LedHandle *led, uint32_t now)
{
    if (led->pat == NULL || led->pat_len == 0 || led->pat_step >= led->pat_len) return true;

    if ((uint32_t)(now - led->pat_step_start_ms) < led->pat[led->pat_step]) return false;

    led->pat_step++;
    if (led->pat_step >= led->pat_len)
    {
        if (!led->pat_loop)
        {
            led_write(led, 0);
            return true;
        }
        led->pat_step = 0;
    }
    led->pat_step_start_ms = now;
    led_write(led, (led->pat_step & 0x01) ? 0 : LED_PWM_MAX);
    return false;
}

/**
 * @brief 呼吸灯步进：正弦映射到 0..255，从灭渐亮再渐灭
 */
static void breathing_step(LedHandle *led, uint32_t now)
{
    if ((uint32_t)(now - led->last_breath_ms) < LED_BREATH_STEP_MS) return;
    led->last_breath_ms = now;

    led->phase += LED_BREATH_STEP_PHASE;
    if (led->phase > 2.0f * PI) led->phase -= 2.0f * PI;

    float brightness = (sinf(led->phase - (float)PI / 2.0f) + 1.0f) / 2.0f;
    led_write(led, (uint8_t)(brightness * (float)LED_PWM_MAX));
}

/**
 * @brief 切换灯效
 * @param pattern 目标灯效（由应用层根据业务状态选择）
 * @return true=已应用或已经是目标灯效；false=手动接管/自检中，暂时不能切换
 */
bool Led_SetPattern(LedHandle *led, LedPattern_t pattern)
{
    if (led == NULL) return false;
    if (led->manual) return false;
    if (!led->boot_done) return false;
    if (pattern == LED_PATTERN_SELF_TEST) return false;   // 自检只由 Led_Attach 启动
    if (pattern == led->pattern) return true;

    led->pattern = pattern;
    led->pat     = NULL;

    uint32_t now = millis();
    switch (pattern)
    {
    case LED_PATTERN_OFF:
        led_write(led, 0);
        break;

    case LED_PATTERN_DOUBLE_BLINK:
        pattern_start(led, PAT_CONFIG, (uint8_t)ARRAY_LEN(PAT_CONFIG), true, now);
        break;

    case LED_PATTERN_SLOW_BLINK:
        pattern_start(led, PAT_CONNECTING, (uint8_t)ARRAY_LEN(PAT_CONNECTING), true, now);
        break;

    case LED_PATTERN_FAIL_BLINK:
        pattern_start(led, PAT_FAILED, (uint8_t)ARRAY_LEN(PAT_FAILED), true, now);
        break;

    case LED_PATTERN_FAST_BLINK:
        pattern_start(led, PAT_CLOUD_WAIT, (uint8_t)ARRAY_LEN(PAT_CLOUD_WAIT), true, now);
        break;

    case LED_PATTERN_BREATH:
        led->phase          = 0.0f;
        led->last_breath_ms = now;
        led_write(led, 0);
        break;

    default:
        break;
    }

    return true;
}

/**
 * @brief 注入 LED 事件回调（日志等由外部实现）
 * @param hook 事件回调；传 NULL 取消
 */
void Led_SetEventHook(LedHandle *led, LedEventHook hook)
{
    if (led != NULL) led->event_hook = hook;
}

/**
 * @brief LED 灯效推进：先跑完上电自检，再按当前灯效模式刷新
 * @note 由外部每轮 loop 调用；手动接管期间直接返回，不刷 LED。
 */
void Led_Tick(LedHandle *led)
{
    if (led == NULL) return;

    uint32_t now = millis();

    if (led->manual) return;

    /* 上电自检阶段：3 短闪 + 1 长闪，只执行一次 */
    if (!led->boot_done)
    {
        if (pattern_step(led, now))
        {
            led->boot_done = true;
            led->pattern   = LED_PATTERN_OFF;
            led_emit(led, LED_EVENT_BOOT_DONE);
        }
        return;
    }

    if (led->pattern == LED_PATTERN_BREATH) breathing_step(led, now);
    else                                    pattern_step(led, now);
}

/**
 * @brief 绑定 LED 实例：保存引脚/电平、清空状态、启动自检节奏
 * @param pin LED 信号脚（GPIO 编号）
 * @param activeLevel 点亮电平：HIGH=高电平点亮，LOW=低电平点亮
 * @note 可对多个 LedHandle 分别调用，实现多路 LED 独立控制；不注册任何循环任务。
 */
void Led_Attach(LedHandle *led, uint8_t pin, uint8_t activeLevel)
{
    if (led == NULL) return;

    // 保留调用方在 Attach 之前注入的事件钩子（用于捕获 BOOT_START），其余状态清零。
    LedEventHook hook = led->event_hook;

    memset(led, 0, sizeof(*led));
    led->pin         = pin;
    led->active_high = (activeLevel == HIGH);
    led->pattern     = LED_PATTERN_SELF_TEST;
    led->last_breath_ms = millis();
    led->event_hook  = hook;

    pinMode(led->pin, OUTPUT);
    led_write(led, 0);
    pattern_start(led, PAT_BOOT, (uint8_t)ARRAY_LEN(PAT_BOOT), false, millis());
    led_emit(led, LED_EVENT_BOOT_START);
}

/**
 * @brief 手动接管 LED（点灯 App / 按键短按使用）
 * @param on true=常亮，false=常灭
 */
void Led_ManualSet(LedHandle *led, bool on)
{
    if (led == NULL) return;

    led->manual     = true;
    led->logical_on = on;
    led->boot_done  = true;          /* 若在自检期间被接管，直接结束自检 */
    led->pattern    = LED_PATTERN_OFF;
    led->pat        = NULL;
    led_write(led, on ? LED_PWM_MAX : 0);
    led_emit(led, on ? LED_EVENT_MANUAL_ON : LED_EVENT_MANUAL_OFF);
}

/**
 * @brief 手动翻转 LED 并接管状态灯
 * @return 翻转后的状态：true=亮，false=灭
 */
bool Led_ManualToggle(LedHandle *led)
{
    if (led == NULL) return false;

    // 自动灯效下首次按键视为“接管并点亮”，之后才是开关翻转；
    // 不能依赖瞬时 PWM 电平（呼吸灯期间 level 一直在变化，结果不可预期）。
    bool on = led->manual ? !led->logical_on : true;
    Led_ManualSet(led, on);
    return on;
}

/**
 * @brief 释放手动接管，恢复 WiFi/云端状态指示（不重新执行上电自检）
 */
void Led_ManualRelease(LedHandle *led)
{
    if (led == NULL) return;

    led->manual     = false;
    led->logical_on = false;
    led->boot_done  = true;
    led->pattern    = LED_PATTERN_OFF;
    led->pat        = NULL;
    led_write(led, 0);
}

/**
 * @brief 当前是否处于手动接管状态
 */
bool Led_IsManual(const LedHandle *led)
{
    return (led != NULL) && led->manual;
}

/**
 * @brief 手动接管时的逻辑开关状态
 * @return 手动接管中且常亮返回 true；自动灯效或常灭返回 false
 */
bool Led_IsOn(const LedHandle *led)
{
    return (led != NULL) && led->manual && led->logical_on;
}

/**
 * @brief 是否仍在上电自检阶段
 */
bool Led_IsBooting(const LedHandle *led)
{
    return (led != NULL) && !led->boot_done;
}
