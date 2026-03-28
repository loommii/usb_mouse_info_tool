/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file nvs_storage.h
 * @brief NVS 存储管理模块
 */

#ifndef NVS_STORAGE_H
#define NVS_STORAGE_H

#include "esp_err.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// NVS 命名空间和键定义
#define NVS_NAMESPACE       "mouse_tool"
#define NVS_KEY_ADMIN_USER  "admin_user"
#define NVS_KEY_ADMIN_HASH  "admin_hash"
#define NVS_KEY_WIFI_SSID   "wifi_ssid"
#define NVS_KEY_WIFI_PASS   "wifi_pass"
#define NVS_KEY_CONFIGURED  "is_configured"

// 密码哈希长度（SHA-256 十六进制字符串，不含 null 终止符）
// 额外 4 字节容错空间，防止某些实现添加额外字符
#define PASSWORD_HASH_LEN   64
#define PASSWORD_HASH_BUF_LEN  (PASSWORD_HASH_LEN + 4)

/**
 * @brief 初始化 NVS
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t nvs_storage_init(void);

/**
 * @brief 检查是否已配置管理员
 * @return true 已配置，false 未配置
 */
bool nvs_is_configured(void);

/**
 * @brief 设置配置状态
 * @param configured 配置状态
 */
void nvs_set_configured(bool configured);

/**
 * @brief 获取管理员账号和密码哈希
 * @param user 用户名缓冲区
 * @param user_size 用户名缓冲区大小
 * @param hash 密码哈希缓冲区
 * @param hash_size 密码哈希缓冲区大小
 * @return ESP_OK 成功，ESP_ERR_NOT_FOUND 未找到
 */
esp_err_t nvs_get_admin_creds(char *user, size_t user_size, char *hash, size_t hash_size);

/**
 * @brief 设置管理员账号和密码哈希
 * @param user 用户名
 * @param password_hash 密码哈希（SHA-256 十六进制字符串）
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t nvs_set_admin_creds(const char *user, const char *password_hash);

/**
 * @brief 获取 WiFi 配置
 * @param ssid SSID 缓冲区
 * @param ssid_size SSID 缓冲区大小
 * @param pass 密码缓冲区
 * @param pass_size 密码缓冲区大小
 * @return true 成功，false 失败
 */
bool nvs_get_wifi_creds(char *ssid, size_t ssid_size, char *pass, size_t pass_size);

/**
 * @brief 设置 WiFi 配置
 * @param ssid SSID
 * @param pass 密码
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t nvs_set_wifi_creds(const char *ssid, const char *pass);

#ifdef __cplusplus
}
#endif

#endif // NVS_STORAGE_H
