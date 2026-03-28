/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file json_converters.h
 * @brief JSON 转换器 - 将结构体转换为 JSON 格式
 */

#ifndef JSON_CONVERTERS_H
#define JSON_CONVERTERS_H

#include "esp_http_server.h"
#include "cJSON.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 将 HTTP 请求转换为 JSON 字符串（完整版）
 * @param req HTTP 请求指针
 * @return JSON 字符串（需要用 free() 释放），失败返回 NULL
 */
char* httpd_req_to_json(httpd_req_t *req);

/**
 * @brief 将 HTTP 请求转换为 JSON 字符串（简化版）
 * @param req HTTP 请求指针
 * @return JSON 字符串（需要用 free() 释放），失败返回 NULL
 */
char* httpd_req_to_json_simple(httpd_req_t *req);

/**
 * @brief 以 JSON 格式打印 HTTP 请求日志
 * @param req HTTP 请求指针
 */
void log_http_request_json(httpd_req_t *req);

#ifdef __cplusplus
}
#endif

#endif // JSON_CONVERTERS_H
