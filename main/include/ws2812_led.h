/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file ws2812_led.h
 * @brief WS2812 LED 驱动模块
 */

#ifndef WS2812_LED_H
#define WS2812_LED_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// LED 配置
#define WS2812_GPIO           GPIO_NUM_48
#define LED_BRIGHTNESS        50
#define LED_BLINK_INTERVAL    500  // 闪烁间隔（毫秒）

/**
 * @brief 初始化 WS2812 LED
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t ws2812_led_init(void);

/**
 * @brief 设置 LED 颜色
 * @param r 红色分量 (0-255)
 * @param g 绿色分量 (0-255)
 * @param b 蓝色分量 (0-255)
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t ws2812_set_color(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief 关闭 LED
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t ws2812_off(void);

/**
 * @brief 启动 LED 闪烁任务
 * @param r 红色分量
 * @param g 绿色分量
 * @param b 蓝色分量
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t ws2812_start_blink(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief 停止 LED 闪烁任务
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t ws2812_stop_blink(void);

#ifdef __cplusplus
}
#endif

#endif // WS2812_LED_H
