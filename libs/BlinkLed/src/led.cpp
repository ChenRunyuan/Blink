/**
 * @file led.cpp
 * @brief LED 驱动实现（只负责灯效节奏，不判断 WiFi/云端业务状态）
 * @details
 *   本文件提供通用的灯效模式，由应用层根据业务状态调用 Led_SetPattern：
 *     - 自检：3 短闪 + 1 长闪（只在上电后执行一次）
 *     - 双短闪、1Hz 慢闪、2Hz 快闪、4 短闪、呼吸灯
 *   手动控制（App/按键）通过 Led_ManualSet/Toggle 接管，灯效推进不再刷 LED；
 *   Led_ManualRelease 可恢复自动灯效。
 *
 *   ==== 解耦约定 ====
 *   不依赖 loop_sched：灯效推进由外部每轮 loop 调用 Led_Tick()；
 *   不依赖 Log/Serial：需要日志时通过 Led_SetEventHook 注入回调。
 *   依赖 led.h、math。
 */

#include "led.h"

#include <math.h>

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

/* ==================== 内部状态 ==================== */
static bool     s_manual       = false;   /* 是否被 App/按键手动接管 */
static bool     s_logical_on   = false;   /* 手动接管时的逻辑开关（不随 PWM 电平变化） */
static uint8_t  s_level        = 0;       /* 当前实际输出占空比（0..255） */
static LedPattern_t s_pattern  = LED_PATTERN_SELF_TEST;
static bool     s_boot_done    = false;   /* 上电自检是否已完成 */

static float    s_phase        = 0.0f;    /* 呼吸灯相位 */
static uint32_t s_last_breath  = 0;       /* 上次呼吸刷新时刻 */

static const uint16_t *s_pat      = NULL; /* 当前节奏表 */
static uint8_t  s_pat_len         = 0;
static bool     s_pat_loop        = false;
static uint8_t  s_pat_step        = 0;
static uint32_t s_pat_step_start  = 0;

static LedEventHook s_event_hook  = NULL; /* 可选事件回调（日志由外部实现） */

/** @brief 触发事件回调（未注册时静默） */
static void led_emit(LedEvent_t event)
{
    if (s_event_hook != NULL) s_event_hook(event);
}

/**
 * @brief 写 LED 占空比，并记录当前电平
 * @param v 0=灭，255=全亮
 * @note 统一走 analogWrite，避免 digitalWrite 与 LEDC 混用导致 GPIO2 仍被 PWM 占用。
 */
static void led_write(uint8_t v)
{
    s_level = v;
    analogWrite(LED_PIN, v);
}

/**
 * @brief 启动一条节奏表
 * @param pat 节奏表（从“亮”开始，奇偶交替）
 * @param len 步数
 * @param loop true=循环，false=执行一次后停止
 * @param now 当前 millis()
 */
static void pattern_start(const uint16_t *pat, uint8_t len, bool loop, uint32_t now)
{
    s_pat            = pat;
    s_pat_len        = len;
    s_pat_loop       = loop;
    s_pat_step       = 0;
    s_pat_step_start = now;
    led_write(LED_PWM_MAX);
}

/**
 * @brief 推进节奏表一步
 * @param now 当前 millis()
 * @return true=非循环节奏已执行完毕
 */
static bool pattern_step(uint32_t now)
{
    if (s_pat == NULL || s_pat_len == 0 || s_pat_step >= s_pat_len) return true;

    if ((uint32_t)(now - s_pat_step_start) < s_pat[s_pat_step]) return false;

    s_pat_step++;
    if (s_pat_step >= s_pat_len)
    {
        if (!s_pat_loop)
        {
            led_write(0);
            return true;
        }
        s_pat_step = 0;
    }
    s_pat_step_start = now;
    led_write((s_pat_step & 0x01) ? 0 : LED_PWM_MAX);
    return false;
}

/**
 * @brief 呼吸灯步进：正弦映射到 0..255，从灭渐亮再渐灭
 * @param now 当前 millis()
 */
static void breathing_step(uint32_t now)
{
    if ((uint32_t)(now - s_last_breath) < LED_BREATH_STEP_MS) return;
    s_last_breath = now;

    s_phase += LED_BREATH_STEP_PHASE;
    if (s_phase > 2.0f * PI) s_phase -= 2.0f * PI;

    float brightness = (sinf(s_phase - (float)PI / 2.0f) + 1.0f) / 2.0f;
    led_write((uint8_t)(brightness * (float)LED_PWM_MAX));
}

/**
 * @brief 切换灯效
 * @param pattern 目标灯效（由应用层根据业务状态选择）
 * @return true=已应用或已经是目标灯效；false=手动接管/自检中，暂时不能切换
 * @note 手动接管期间或上电自检未完成时忽略，避免打断自检/手动控制。
 */
bool Led_SetPattern(LedPattern_t pattern)
{
    if (s_manual) return false;
    if (!s_boot_done) return false;
    if (pattern == LED_PATTERN_SELF_TEST) return false;   // 自检只由 Led_Init 启动
    if (pattern == s_pattern) return true;

    s_pattern = pattern;
    s_pat     = NULL;

    uint32_t now = millis();
    switch (pattern)
    {
    case LED_PATTERN_OFF:
        led_write(0);
        break;

    case LED_PATTERN_DOUBLE_BLINK:
        pattern_start(PAT_CONFIG, (uint8_t)ARRAY_LEN(PAT_CONFIG), true, now);
        break;

    case LED_PATTERN_SLOW_BLINK:
        pattern_start(PAT_CONNECTING, (uint8_t)ARRAY_LEN(PAT_CONNECTING), true, now);
        break;

    case LED_PATTERN_FAIL_BLINK:
        pattern_start(PAT_FAILED, (uint8_t)ARRAY_LEN(PAT_FAILED), true, now);
        break;

    case LED_PATTERN_FAST_BLINK:
        pattern_start(PAT_CLOUD_WAIT, (uint8_t)ARRAY_LEN(PAT_CLOUD_WAIT), true, now);
        break;

    case LED_PATTERN_BREATH:
        s_phase       = 0.0f;
        s_last_breath = now;
        led_write(0);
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
void Led_SetEventHook(LedEventHook hook)
{
    s_event_hook = hook;
}

/**
 * @brief LED 灯效推进：先跑完上电自检，再按当前灯效模式刷新
 * @note 由外部每轮 loop 调用（可注册进任意调度器，也可在 loop() 直接调用）。
 *       手动接管期间直接返回，不刷 LED。
 *       具体切到哪种灯效由应用层调用 Led_SetPattern 决定。
 */
void Led_Tick(void)
{
    uint32_t now = millis();

    if (s_manual) return;

    /* 上电自检阶段：3 短闪 + 1 长闪，只执行一次 */
    if (!s_boot_done)
    {
        if (pattern_step(now))
        {
            s_boot_done = true;
            s_pattern   = LED_PATTERN_OFF;
            led_emit(LED_EVENT_BOOT_DONE);
        }
        return;
    }

    if (s_pattern == LED_PATTERN_BREATH) breathing_step(now);
    else                                pattern_step(now);
}

/**
 * @brief 初始化 LED：配置 GPIO、启动自检节奏
 * @note 由应用层在启动时调用一次；本函数不注册任何循环任务。
 */
void Led_Init(void)
{
    pinMode(LED_PIN, OUTPUT);

    s_manual      = false;
    s_logical_on  = false;
    s_boot_done   = false;
    s_pattern     = LED_PATTERN_SELF_TEST;
    s_phase       = 0.0f;
    s_last_breath = millis();

    led_write(0);
    pattern_start(PAT_BOOT, (uint8_t)ARRAY_LEN(PAT_BOOT), false, millis());
    led_emit(LED_EVENT_BOOT_START);
}

/**
 * @brief 手动接管 LED（点灯 App / 按键短按使用）
 * @param on true=常亮，false=常灭
 * @note 接管后灯效推进不再刷 LED；Led_ManualRelease 可恢复状态指示。
 */
void Led_ManualSet(bool on)
{
    s_manual      = true;
    s_logical_on  = on;
    s_boot_done   = true;          /* 若在自检期间被接管，直接结束自检 */
    s_pattern     = LED_PATTERN_OFF;
    s_pat         = NULL;
    led_write(on ? LED_PWM_MAX : 0);
    led_emit(on ? LED_EVENT_MANUAL_ON : LED_EVENT_MANUAL_OFF);
}

/**
 * @brief 手动翻转 LED 并接管状态灯
 * @return 翻转后的状态：true=亮，false=灭
 */
bool Led_ManualToggle(void)
{
    // 自动灯效下首次按键视为“接管并点亮”，之后才是开关翻转；
    // 不能依赖瞬时 PWM 电平（呼吸灯期间 s_level 一直在变化，结果不可预期）。
    bool on = s_manual ? !s_logical_on : true;
    Led_ManualSet(on);
    return on;
}

/**
 * @brief 释放手动接管，恢复 WiFi/云端状态指示
 * @note 不重新执行上电自检。
 */
void Led_ManualRelease(void)
{
    s_manual     = false;
    s_logical_on = false;
    s_boot_done  = true;
    s_pattern    = LED_PATTERN_OFF;
    s_pat        = NULL;
    led_write(0);
}

/**
 * @brief 当前是否处于手动接管状态
 */
bool Led_IsManual(void)
{
    return s_manual;
}

/**
 * @brief 手动接管时的逻辑开关状态
 * @return 手动接管中且常亮返回 true；自动灯效或常灭返回 false
 */
bool Led_IsOn(void)
{
    return s_manual ? s_logical_on : false;
}

/**
 * @brief 是否仍在上电自检阶段
 */
bool Led_IsBooting(void)
{
    return !s_boot_done;
}

