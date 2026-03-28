/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "http_server.h"
#include "http_handlers.h"
#include "esp_log.h"

static const char *TAG = "HTTP_SERVER";
static httpd_handle_t s_server = NULL;

esp_err_t http_server_start(void)
{
    if (s_server != NULL) {
        ESP_LOGW(TAG, "服务器已启动");
        return ESP_ERR_INVALID_STATE;
    }
    
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = HTTP_SERVER_MAX_URI_HANDLERS;
    config.lru_purge_enable = HTTP_SERVER_LRU_PURGE_ENABLE;
    config.max_open_sockets = HTTP_SERVER_MAX_OPEN_SOCKETS;
    
    esp_err_t ret = httpd_start(&s_server, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "启动 HTTP 服务器失败：%s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "HTTP 服务器已启动");
    return ESP_OK;
}

esp_err_t http_server_stop(void)
{
    if (s_server == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    esp_err_t ret = httpd_stop(s_server);
    s_server = NULL;
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "停止 HTTP 服务器失败：%s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "HTTP 服务器已停止");
    return ESP_OK;
}

esp_err_t http_server_register_handlers(void)
{
    if (s_server == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    // 页面路由
    httpd_uri_t index_uri = {"/", HTTP_GET, index_handler, NULL};
    httpd_uri_t login_uri = {"/login", HTTP_GET, login_page_handler, NULL};
    httpd_uri_t setup_uri = {"/setup", HTTP_GET, setup_page_handler, NULL};
    httpd_uri_t admin_uri = {"/admin", HTTP_GET, admin_page_handler, NULL};
    
    // API 路由
    httpd_uri_t api_login_uri = {"/api/login", HTTP_POST, api_login_handler, NULL};
    httpd_uri_t api_logout_uri = {"/api/logout", HTTP_GET, api_logout_handler, NULL};
    httpd_uri_t api_setup_admin_uri = {"/api/setup_admin", HTTP_POST, api_setup_admin_handler, NULL};
    httpd_uri_t api_is_setup_uri = {"/api/is_setup", HTTP_GET, api_is_setup_handler, NULL};
    httpd_uri_t api_status_uri = {"/api/status", HTTP_GET, api_status_handler, NULL};
    httpd_uri_t api_scan_wifi_uri = {"/api/scan_wifi", HTTP_GET, api_scan_wifi_handler, NULL};
    httpd_uri_t api_connect_wifi_uri = {"/api/connect_wifi", HTTP_POST, api_connect_wifi_handler, NULL};
    httpd_uri_t api_try_connect_uri = {"/api/try_connect", HTTP_POST, api_try_connect_handler, NULL};
    
    // 注册所有路由
    httpd_register_uri_handler(s_server, &index_uri);
    httpd_register_uri_handler(s_server, &login_uri);
    httpd_register_uri_handler(s_server, &setup_uri);
    httpd_register_uri_handler(s_server, &admin_uri);
    httpd_register_uri_handler(s_server, &api_login_uri);
    httpd_register_uri_handler(s_server, &api_logout_uri);
    httpd_register_uri_handler(s_server, &api_setup_admin_uri);
    httpd_register_uri_handler(s_server, &api_is_setup_uri);
    httpd_register_uri_handler(s_server, &api_status_uri);
    httpd_register_uri_handler(s_server, &api_scan_wifi_uri);
    httpd_register_uri_handler(s_server, &api_connect_wifi_uri);
    httpd_register_uri_handler(s_server, &api_try_connect_uri);
    
    ESP_LOGI(TAG, "所有路由处理器已注册");
    return ESP_OK;
}
