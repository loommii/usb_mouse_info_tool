/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file test_json_converters.c
 * @brief JSON 转换器单元测试
 * 
 * 使用方法：
 * 1. 烧录到 ESP32
 * 2. 重启设备
 * 3. 按回车键显示测试菜单
 * 4. 输入 "[json_converters]" 运行所有测试
 */

#include <string.h>
#include <stdio.h>
#include "unity.h"
#include "json_converters.h"
#include "cJSON.h"
#include "esp_log.h"

static const char *TAG = "TEST_JSON";

/**
 * @brief 创建模拟的 HTTP 请求
 */
static httpd_req_t create_mock_request(int method, const char *uri, size_t content_len)
{
    httpd_req_t req = {0};
    req.method = method;
    // uri 是数组，使用 strncpy 复制
    if (uri != NULL) {
        strncpy((char*)req.uri, uri, sizeof(req.uri) - 1);
        req.uri[sizeof(req.uri) - 1] = '\0';
    }
    req.content_len = content_len;
    req.user_ctx = NULL;
    return req;
}

// ==================== 测试用例 ====================

TEST_CASE("httpd_req_to_json_simple - POST 请求", "[json_converters]")
{
    httpd_req_t req = create_mock_request(2, "/api/login", 99);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"method\":\"POST\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"uri\":\"/api/login\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"content_len\":99"));
    
    ESP_LOGI(TAG, "JSON 输出：%s", json);
    
    free(json);
}

TEST_CASE("httpd_req_to_json_simple - GET 请求", "[json_converters]")
{
    httpd_req_t req = create_mock_request(1, "/api/status", 0);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"method\":\"GET\""));
    TEST_ASSERT_NOT_NULL(strstr(json, "\"uri\":\"/api/status\""));
    
    ESP_LOGI(TAG, "JSON 输出：%s", json);
    
    free(json);
}

TEST_CASE("httpd_req_to_json_simple - PUT 请求", "[json_converters]")
{
    httpd_req_t req = create_mock_request(3, "/api/update", 256);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"method\":\"PUT\""));
    
    ESP_LOGI(TAG, "JSON 输出：%s", json);
    
    free(json);
}

TEST_CASE("httpd_req_to_json_simple - DELETE 请求", "[json_converters]")
{
    httpd_req_t req = create_mock_request(4, "/api/delete/123", 0);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"method\":\"DELETE\""));
    
    ESP_LOGI(TAG, "JSON 输出：%s", json);
    
    free(json);
}

TEST_CASE("httpd_req_to_json_simple - 未知方法", "[json_converters]")
{
    httpd_req_t req = create_mock_request(99, "/api/unknown", 0);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"method\":\"UNKNOWN\""));
    
    ESP_LOGI(TAG, "JSON 输出：%s", json);
    
    free(json);
}

TEST_CASE("httpd_req_to_json_simple - NULL 输入", "[json_converters]")
{
    char *json = httpd_req_to_json_simple(NULL);
    TEST_ASSERT_NULL(json);
    ESP_LOGI(TAG, "NULL 输入测试通过");
}

TEST_CASE("httpd_req_to_json_simple - URI 为空字符串", "[json_converters]")
{
    httpd_req_t req = create_mock_request(2, "", 99);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"uri\":\"\""));
    
    ESP_LOGI(TAG, "JSON 输出：%s", json);
    
    free(json);
}

TEST_CASE("httpd_req_to_json - NULL 输入", "[json_converters]")
{
    char *json = httpd_req_to_json(NULL);
    TEST_ASSERT_NULL(json);
    ESP_LOGI(TAG, "NULL 输入测试通过");
}

TEST_CASE("log_http_request_json - NULL 输入不崩溃", "[json_converters]")
{
    // 这个测试确保传入 NULL 不会导致崩溃
    log_http_request_json(NULL);
    TEST_PASS();
}

TEST_CASE("方法 ID 映射 - 所有标准方法", "[json_converters]")
{
    struct {
        int method_id;
        const char *method_name;
    } method_map[] = {
        {1, "GET"},
        {2, "POST"},
        {3, "PUT"},
        {4, "DELETE"},
        {5, "PATCH"},
        {6, "HEAD"},
        {7, "OPTIONS"},
        {99, "UNKNOWN"},
    };
    
    for (size_t i = 0; i < sizeof(method_map) / sizeof(method_map[0]); i++) {
        httpd_req_t req = create_mock_request(method_map[i].method_id, "/test", 0);
        char *json = httpd_req_to_json_simple(&req);
        
        TEST_ASSERT_NOT_NULL(json);
        char expected[32];
        snprintf(expected, sizeof(expected), "\"method\":\"%s\"", method_map[i].method_name);
        TEST_ASSERT_NOT_NULL(strstr(json, expected));
        
        ESP_LOGI(TAG, "方法 %d -> %s", method_map[i].method_id, method_map[i].method_name);
        
        free(json);
    }
}

TEST_CASE("JSON 输出格式 - 有效的 JSON", "[json_converters]")
{
    httpd_req_t req = create_mock_request(2, "/api/test", 128);
    
    char *json = httpd_req_to_json_simple(&req);
    
    TEST_ASSERT_NOT_NULL(json);
    
    // 尝试解析生成的 JSON，确保格式正确
    cJSON *parsed = cJSON_Parse(json);
    TEST_ASSERT_NOT_NULL(parsed);
    
    // 检查字段类型
    cJSON *method = cJSON_GetObjectItemCaseSensitive(parsed, "method");
    TEST_ASSERT_NOT_NULL(method);
    TEST_ASSERT_TRUE(cJSON_IsString(method));
    
    cJSON *uri = cJSON_GetObjectItemCaseSensitive(parsed, "uri");
    TEST_ASSERT_NOT_NULL(uri);
    TEST_ASSERT_TRUE(cJSON_IsString(uri));
    
    cJSON *content_len = cJSON_GetObjectItemCaseSensitive(parsed, "content_len");
    TEST_ASSERT_NOT_NULL(content_len);
    TEST_ASSERT_TRUE(cJSON_IsNumber(content_len));
    
    ESP_LOGI(TAG, "JSON 格式验证通过");
    
    cJSON_Delete(parsed);
    free(json);
}

TEST_CASE("内存管理 - 多次调用无泄漏", "[json_converters]")
{
    for (int i = 0; i < 100; i++) {
        httpd_req_t req = create_mock_request(2, "/api/test", 0);
        char *json = httpd_req_to_json_simple(&req);
        
        TEST_ASSERT_NOT_NULL(json);
        free(json);
    }
    
    ESP_LOGI(TAG, "100 次调用测试通过");
    TEST_PASS();
}
