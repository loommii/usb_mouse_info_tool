/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file http_handlers.h
 * @brief HTTP 请求处理函数
 */

#ifndef HTTP_HANDLERS_H
#define HTTP_HANDLERS_H

#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

// ==================== 页面处理函数 ====================

/**
 * @brief 首页处理（重定向）
 */
esp_err_t index_handler(httpd_req_t *req);

/**
 * @brief 登录页面处理
 */
esp_err_t login_page_handler(httpd_req_t *req);

/**
 * @brief 管理员设置页面处理
 */
esp_err_t setup_page_handler(httpd_req_t *req);

/**
 * @brief 管理后台页面处理
 */
esp_err_t admin_page_handler(httpd_req_t *req);

// ==================== API 处理函数 ====================

/**
 * @brief 登录 API 处理
 */
esp_err_t api_login_handler(httpd_req_t *req);

/**
 * @brief 登出 API 处理
 */
esp_err_t api_logout_handler(httpd_req_t *req);

/**
 * @brief 设置管理员 API 处理
 */
esp_err_t api_setup_admin_handler(httpd_req_t *req);

/**
 * @brief 检查管理员设置 API 处理
 */
esp_err_t api_is_setup_handler(httpd_req_t *req);

/**
 * @brief 获取设备状态 API 处理
 */
esp_err_t api_status_handler(httpd_req_t *req);

/**
 * @brief 扫描 WiFi API 处理
 */
esp_err_t api_scan_wifi_handler(httpd_req_t *req);

/**
 * @brief 连接 WiFi API 处理（AP 模式）
 */
esp_err_t api_connect_wifi_handler(httpd_req_t *req);

/**
 * @brief 尝试连接 WiFi API 处理（STA 模式）
 */
esp_err_t api_try_connect_handler(httpd_req_t *req);

#ifdef __cplusplus
}
#endif

#endif // HTTP_HANDLERS_H
