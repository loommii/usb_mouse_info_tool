/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file wifi_config.h
 * @brief WiFi 配置管理模块
 */

#ifndef WIFI_CONFIG_H
#define WIFI_CONFIG_H

#include "esp_err.h"
#include "esp_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

// WiFi 配置
#define WIFI_MAX_RETRY      3
#define AP_SSID             "ESP32-MouseTool"
#define AP_PASSWORD         ""
#define AP_MAX_CONN         4

// WiFi 事件组位定义
#define WIFI_CONNECTED_BIT  BIT0

/**
 * @brief 初始化 WiFi
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t wifi_config_init(void);

/**
 * @brief 获取 WiFi 事件组句柄
 * @return EventGroupHandle_t 事件组句柄
 */
void* wifi_config_get_event_group(void);

/**
 * @brief 获取当前 WiFi 模式
 * @return wifi_mode_t WiFi 模式
 */
wifi_mode_t wifi_config_get_mode(void);

/**
 * @brief 等待 WiFi 连接
 * @param timeout_ms 超时时间（毫秒）
 * @return true 连接成功，false 超时
 */
bool wifi_config_wait_connected(uint32_t timeout_ms);

/**
 * @brief 获取当前 IP 地址
 * @param ip_str IP 地址字符串缓冲区
 * @param size 缓冲区大小
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t wifi_config_get_ip(char *ip_str, size_t size);

/**
 * @brief 启动 AP 模式
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t wifi_config_start_ap(void);

/**
 * @brief 启动 STA 模式并尝试连接
 * @param ssid SSID
 * @param password 密码
 * @param timeout_ms 连接超时（毫秒）
 * @return ESP_OK 连接成功，其他 失败
 */
esp_err_t wifi_config_connect_sta(const char *ssid, const char *password, uint32_t timeout_ms);

/**
 * @brief 执行 WiFi 扫描
 * @param ap_records AP 记录数组
 * @param number 记录数量（输入/输出）
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t wifi_config_scan(wifi_ap_record_t *ap_records, uint16_t *number);

#ifdef __cplusplus
}
#endif

#endif // WIFI_CONFIG_H
