/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file auth_manager.h
 * @brief 认证管理模块
 */

#ifndef AUTH_MANAGER_H
#define AUTH_MANAGER_H

#include "esp_http_server.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Cookie 配置
#define COOKIE_MAX_AGE  86400  // 24 小时

/**
 * @brief 初始化认证管理器
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t auth_manager_init(void);

/**
 * @brief 检查请求是否已认证
 * @param req HTTP 请求
 * @return true 已认证，false 未认证
 */
bool auth_check_session(httpd_req_t *req);

/**
 * @brief 验证用户凭据
 * @param username 用户名
 * @param password_hash 密码哈希（SHA-256 十六进制字符串）
 * @return true 验证成功，false 失败
 */
bool auth_verify_credentials(const char *username, const char *password_hash);

/**
 * @brief 创建会话（设置 Cookie）
 * @param req HTTP 请求
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t auth_create_session(httpd_req_t *req);

/**
 * @brief 销毁会话（清除 Cookie）
 * @param req HTTP 请求
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t auth_destroy_session(httpd_req_t *req);

#ifdef __cplusplus
}
#endif

#endif // AUTH_MANAGER_H
