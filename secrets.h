/**
 * @file secrets.h
 * @brief 密钥配置模板（随仓库提交，密钥固定为 ****）
 * @details
 *   仓库中只保留占位密钥；真实密钥放在同目录的 secrets.local.h（已被 .gitignore 忽略）。
 *   创建方法：复制 secrets.local.example.h 为 secrets.local.h，再填入密钥。
 *   编译时若存在 secrets.local.h，会优先使用其中定义的 BLINKER_AUTH_KEY。
 */
#ifndef __BLINK_SECRETS_H__
#define __BLINK_SECRETS_H__

#if defined(__has_include)
#  if __has_include("secrets.local.h")
#    include "secrets.local.h"
#  endif
#endif

#ifndef BLINKER_AUTH_KEY
#define BLINKER_AUTH_KEY "****"
#endif

#endif // __BLINK_SECRETS_H__
