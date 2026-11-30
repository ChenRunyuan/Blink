/**
 * @file secrets.local.example.h
 * @brief 本地密钥配置示例（复制后使用）
 * @details
 *   1. 复制本文件为 secrets.local.h：
 *        Windows:      Copy-Item secrets.local.example.h secrets.local.h
 *        macOS/Linux:  cp secrets.local.example.h secrets.local.h
 *   2. 打开 secrets.local.h，把下面的占位内容替换为点灯控制台分配的 Secret Key。
 *   3. secrets.local.h 已被 .gitignore 忽略，不会提交；不要直接修改 secrets.h。
 */
#ifndef __BLINK_SECRETS_LOCAL_H__
#define __BLINK_SECRETS_LOCAL_H__

// 替换为你的点灯 Secret Key
#define BLINKER_AUTH_KEY "在此填入你的 Secret Key"

#endif // __BLINK_SECRETS_LOCAL_H__
