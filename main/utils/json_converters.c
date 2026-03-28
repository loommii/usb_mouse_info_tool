/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file json_converters.c
 * @brief JSON 转换器 - 将结构体转换为 JSON 格式
 */

#include "json_converters.h"
#include "cJSON.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include <string.h>

static const char *TAG = "JSON_CONVERTERS";

/**
 * @brief 将 HTTP 方法 ID 转换为字符串
 * @param method HTTP 方法 ID
 * @return 方法名称字符串
 */
static const char* method_id_to_string(int method)
{
    switch (method) {
        case 1: return "GET";
        case 2: return "POST";
        case 3: return "PUT";
        case 4: return "DELETE";
        case 5: return "PATCH";
        case 6: return "HEAD";
        case 7: return "OPTIONS";
        default: return "UNKNOWN";
    }
}

char* httpd_req_to_json(httpd_req_t *req)
{
    if (req == NULL) {
        ESP_LOGW(TAG, "req 为 NULL");
        return NULL;
    }
    
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        ESP_LOGE(TAG, "创建 cJSON 对象失败");
        return NULL;
    }
    
    // 1. 添加方法（字符串名称和 ID）
    const char *method_str = method_id_to_string(req->method);
    cJSON_AddStringToObject(root, "method", method_str);
    cJSON_AddNumberToObject(root, "method_id", req->method);
    
    // 2. 添加 URI（uri 是数组，不是指针，所以不需要 NULL 检查）
    cJSON_AddStringToObject(root, "uri", req->uri);
    
    // 3. 添加内容长度
    cJSON_AddNumberToObject(root, "content_len", req->content_len);
    
    // 4. 添加用户上下文指针（仅用于调试）
    cJSON_AddStringToObject(root, "user_ctx", 
                            req->user_ctx != NULL ? "valid" : "NULL");
    
    // 5. 获取并添加请求头
    cJSON *headers = cJSON_CreateObject();
    if (headers == NULL) {
        cJSON_Delete(root);
        ESP_LOGE(TAG, "创建 headers 对象失败");
        return NULL;
    }
    
    char value[256];
    const char *header_names[] = {
        "Host", "User-Agent", "Accept", "Accept-Language",
        "Accept-Encoding", "Connection", "Referer", "Origin",
        "Content-Type", "Content-Length", "Cookie", NULL
    };
    
    for (int i = 0; header_names[i] != NULL; i++) {
        memset(value, 0, sizeof(value));
        esp_err_t err = httpd_req_get_hdr_value_str(req, header_names[i], 
                                                     value, sizeof(value));
        if (err == ESP_OK && value[0] != '\0') {
            cJSON_AddStringToObject(headers, header_names[i], value);
        }
    }
    cJSON_AddItemToObject(root, "headers", headers);
    
    // 6. 转换为字符串
    char *json_str = cJSON_PrintUnformatted(root);
    if (json_str == NULL) {
        ESP_LOGE(TAG, "转换为 JSON 字符串失败");
        cJSON_Delete(root);
        return NULL;
    }
    
    // 7. 释放 cJSON 对象（但保留返回的字符串）
    cJSON_Delete(root);
    
    return json_str;
}

char* httpd_req_to_json_simple(httpd_req_t *req)
{
    if (req == NULL) {
        return NULL;
    }
    
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return NULL;
    }
    
    // 方法名称
    const char *method_str = method_id_to_string(req->method);
    cJSON_AddStringToObject(root, "method", method_str);
    
    // URI（uri 是数组，不是指针，直接添加）
    cJSON_AddStringToObject(root, "uri", req->uri);
    
    // 内容长度
    cJSON_AddNumberToObject(root, "content_len", req->content_len);
    
    // 转换为字符串
    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    
    return json_str;
}

void log_http_request_json(httpd_req_t *req)
{
    if (req == NULL) {
        ESP_LOGI(TAG, "HTTP 请求：req=NULL");
        return;
    }
    
    char *json_str = httpd_req_to_json_simple(req);
    if (json_str != NULL) {
        ESP_LOGI(TAG, "HTTP 请求 JSON: %s", json_str);
        free(json_str);
    } else {
        ESP_LOGI(TAG, "HTTP 请求：method=%d, uri=%s, content_len=%d",
                 req->method, req->uri ? req->uri : "NULL", req->content_len);
    }
}
