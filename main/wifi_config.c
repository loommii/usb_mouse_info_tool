/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "wifi_config.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include <string.h>

static const char *TAG = "WIFI_CONFIG";
static EventGroupHandle_t s_wifi_event_group = NULL;
static int s_retry_count = 0;
static char s_ip_address[32] = "";  // 初始化为空字符串

// WiFi 事件处理
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_AP_STACONNECTED) {
            ESP_LOGI(TAG, "设备连接 AP");
        } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
            ESP_LOGI(TAG, "设备断开 AP");
        } else if (event_id == WIFI_EVENT_STA_START) {
            // ⭐ 不自动连接！由 app_main.c 手动控制
            ESP_LOGI(TAG, "STA 已启动（不自动连接）");
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            // ⭐ 打印断开原因
            wifi_event_sta_disconnected_t *event = (wifi_event_sta_disconnected_t *)event_data;
            ESP_LOGW(TAG, "WiFi 断开：SSID=%.*s, 原因=%d (%s)", 
                     event->ssid_len, event->ssid, event->reason,
                     esp_err_to_name(event->reason));
            s_ip_address[0] = '\0';
        } else if (event_id == WIFI_EVENT_STA_CONNECTED) {
            // ⭐ 新增：WiFi 连接成功（不等待 IP）
            ESP_LOGI(TAG, "WiFi 连接成功（等待 IP...）");
            xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        snprintf(s_ip_address, sizeof(s_ip_address), IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "已获取 IP 地址：%s", s_ip_address);
    }
}

esp_err_t wifi_config_init(void)
{
    if (s_wifi_event_group != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    s_wifi_event_group = xEventGroupCreate();
    
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));
    
    ESP_LOGI(TAG, "WiFi 配置初始化完成");
    return ESP_OK;
}

void* wifi_config_get_event_group(void)
{
    return s_wifi_event_group;
}

wifi_mode_t wifi_config_get_mode(void)
{
    wifi_mode_t mode;
    esp_wifi_get_mode(&mode);
    return mode;
}

bool wifi_config_wait_connected(uint32_t timeout_ms)
{
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT,
                                            pdTRUE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    return ((bits & WIFI_CONNECTED_BIT) != 0);
}

esp_err_t wifi_config_get_ip(char *ip_str, size_t size)
{
    if (strlen(s_ip_address) == 0) {
        return ESP_ERR_NOT_FOUND;
    }
    strncpy(ip_str, s_ip_address, size - 1);
    return ESP_OK;
}

esp_err_t wifi_config_start_ap(void)
{
    esp_netif_create_default_wifi_ap();
    
    wifi_config_t ap_config = {
        .ap = {
            .ssid = AP_SSID,
            .ssid_len = strlen(AP_SSID),
            .password = AP_PASSWORD,
            .max_connection = AP_MAX_CONN,
            .authmode = WIFI_AUTH_OPEN
        }
    };
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    ESP_LOGI(TAG, "AP 已启动：%s", AP_SSID);
    return ESP_OK;
}

esp_err_t wifi_config_connect_sta(const char *ssid, const char *password, uint32_t timeout_ms)
{
    esp_netif_create_default_wifi_sta();
    
    wifi_config_t sta_config = {0};
    strncpy((char*)sta_config.sta.ssid, ssid, sizeof(sta_config.sta.ssid) - 1);
    strncpy((char*)sta_config.sta.password, password, sizeof(sta_config.sta.password) - 1);
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    ESP_LOGI(TAG, "正在连接 WiFi: %s", ssid);
    
    if (wifi_config_wait_connected(timeout_ms)) {
        ESP_LOGI(TAG, "WiFi 连接成功");
        return ESP_OK;
    } else {
        ESP_LOGW(TAG, "WiFi 连接超时");
        return ESP_ERR_TIMEOUT;
    }
}

esp_err_t wifi_config_scan(wifi_ap_record_t *ap_records, uint16_t *number)
{
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time = {.active = {.min = 100, .max = 200}}
    };
    
    esp_err_t err = esp_wifi_scan_start(&scan_config, true);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "启动扫描失败：%s", esp_err_to_name(err));
        return err;
    }
    
    err = esp_wifi_scan_get_ap_records(number, ap_records);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "获取扫描结果失败：%s", esp_err_to_name(err));
        return err;
    }
    
    ESP_LOGI(TAG, "扫描完成，找到 %d 个 WiFi", *number);
    return ESP_OK;
}
