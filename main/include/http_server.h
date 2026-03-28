/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file http_server.h
 * @brief HTTP 服务器模块
 */

#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// HTTP 服务器配置
#define HTTP_SERVER_MAX_URI_HANDLERS   16
#define HTTP_SERVER_MAX_OPEN_SOCKETS   4
#define HTTP_SERVER_LRU_PURGE_ENABLE   true

/**
 * @brief 启动 HTTP 服务器
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t http_server_start(void);

/**
 * @brief 停止 HTTP 服务器
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t http_server_stop(void);

/**
 * @brief 注册所有路由处理器
 * @return ESP_OK 成功，其他 失败
 */
esp_err_t http_server_register_handlers(void);

#ifdef __cplusplus
}
#endif

#endif // HTTP_SERVER_H
