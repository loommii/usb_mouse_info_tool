/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file reset_button.h
 * @brief 重置按钮模块
 */

#ifndef RESET_BUTTON_H
#define RESET_BUTTON_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// 重置按钮配置
#define BOOT_BUTTON_GPIO      GPIO_NUM_0
#define LED_BLINK_START_MS    1000   // 1 秒后开始闪烁
#define LED_BLINK_DURATION    4000   // 闪烁 4 秒后擦除

/**
 * @brief 初始化重置按钮
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t reset_button_init(void);

/**
 * @brief 启动重置按钮检测任务
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t reset_button_start_task(void);

#ifdef __cplusplus
}
#endif

#endif // RESET_BUTTON_H
