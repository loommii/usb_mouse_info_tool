/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "nvs_storage.h"
#include "wifi_config.h"
#include "http_server.h"
#include "ws2812_led.h"
#include "reset_button.h"
#include "auth_manager.h"

static const char *TAG = "APP_MAIN";
#define VERSION_STRING  "1.1.0"

// WiFi 扫描缓存（用于 AP 模式）
wifi_ap_record_t g_scan_cache[20];
uint16_t g_scan_count = 0;

void app_main(void)
{
    ESP_LOGI(TAG, "=================================");
    ESP_LOGI(TAG, "ESP32 配网工具 v%s", VERSION_STRING);
    ESP_LOGI(TAG, "=================================");

    // 1. 系统初始化
    ESP_ERROR_CHECK(nvs_storage_init());      // NVS 初始化
    ESP_ERROR_CHECK(wifi_config_init());      // WiFi 初始化
    ESP_ERROR_CHECK(ws2812_led_init());       // LED/按钮初始化
    ESP_ERROR_CHECK(reset_button_init());
    ESP_ERROR_CHECK(reset_button_start_task());
    ESP_ERROR_CHECK(auth_manager_init());     // 认证管理器初始化

    // 2. 从 NVS 读取 WiFi 配置
    char ssid[33], pass[65];
    bool has_config = nvs_get_wifi_creds(ssid, sizeof(ssid), pass, sizeof(pass));
    ESP_LOGI(TAG, "NVS 配置：has_config=%d, SSID=%s, 密码长度=%d", 
             has_config, has_config ? ssid : "N/A", has_config ? strlen(pass) : 0);

    // 3. ⭐ 启动 STA 模式并扫描 WiFi 列表（无论是否有配置）
    ESP_LOGI(TAG, "启动 STA 模式并扫描 WiFi...");

    // ⭐ 创建默认的 STA 网络接口（启用 DHCP 客户端）
    esp_netif_create_default_wifi_sta();

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    vTaskDelay(pdMS_TO_TICKS(500));

    // 被动扫描 WiFi
    wifi_scan_config_t scan_config = {0};
    scan_config.scan_type = WIFI_SCAN_TYPE_PASSIVE;
    scan_config.scan_time.passive = 200;
    esp_err_t scan_err = esp_wifi_scan_start(&scan_config, true);

    // 获取扫描结果并保存
    wifi_ap_record_t ap_records[20];
    uint16_t number = 20;
    if (scan_err == ESP_OK) {
        esp_err_t get_err = esp_wifi_scan_get_ap_records(&number, ap_records);
        if (get_err == ESP_OK) {
            g_scan_count = (number > 20) ? 20 : number;
            memcpy(g_scan_cache, ap_records, sizeof(wifi_ap_record_t) * g_scan_count);
            ESP_LOGI(TAG, "扫描完成，找到 %d 个 WiFi", g_scan_count);
        } else {
            ESP_LOGW(TAG, "获取扫描结果失败：%s", esp_err_to_name(get_err));
            g_scan_count = 0;
        }
    } else {
        ESP_LOGW(TAG, "扫描失败：%s", esp_err_to_name(scan_err));
        g_scan_count = 0;
    }

    // 4. 根据配置决定是否连接
    bool connected = false;
    if (has_config) {
        ESP_LOGI(TAG, "尝试连接 WiFi: %s, 密码长度：%d", ssid, strlen(pass));

        // 打印 WiFi 配置详情
        wifi_config_t sta_config = {0};
        strncpy((char*)sta_config.sta.ssid, ssid, sizeof(sta_config.sta.ssid) - 1);
        strncpy((char*)sta_config.sta.password, pass, sizeof(sta_config.sta.password) - 1);

        // 打印密码的每个字符（用于调试）
        ESP_LOGI(TAG, "密码字符：");
        for (int i = 0; i < strlen(pass); i++) {
            ESP_LOGI(TAG, "  [%d]: '%c' (ASCII=%d)", i, pass[i], pass[i]);
        }

        // 设置自动认证模式（让 ESP32 自动协商加密方式）
        sta_config.sta.threshold.authmode = WIFI_AUTH_OPEN;

        ESP_LOGI(TAG, "WiFi 配置：SSID=%s, 密码长度=%d", ssid, strlen(pass));

        esp_wifi_set_config(WIFI_IF_STA, &sta_config);
        esp_wifi_connect();

        // 等待连接（10 秒超时，给 DHCP 足够时间）
        if (wifi_config_wait_connected(10000)) {
            ESP_LOGI(TAG, "WiFi 连接成功，等待获取 IP (最多 30 秒)...");
            
            // 等待 IP 地址（最多等待 30 秒，每 100ms 检查一次）
            bool got_ip = false;
            for (int i = 0; i < 300; i++) {
                char ip_str[32];
                if (wifi_config_get_ip(ip_str, sizeof(ip_str)) == ESP_OK && 
                    strlen(ip_str) > 0 && 
                    strcmp(ip_str, "0.0.0.0") != 0) {
                    ESP_LOGI(TAG, "已获取 IP 地址：%s (耗时 %.1f 秒)", ip_str, i * 0.1);
                    connected = true;
                    got_ip = true;
                    break;
                }
                // 每 3 秒打印一次进度
                if (i % 30 == 0 && i > 0) {
                    ESP_LOGI(TAG, "等待 IP... (%.1f 秒)", i * 0.1);
                }
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            
            if (!got_ip) {
                ESP_LOGW(TAG, "获取 IP 超时 (30 秒)，进入 AP 模式");
                esp_wifi_disconnect();
                esp_wifi_stop();
            }
        } else {
            ESP_LOGW(TAG, "WiFi 连接超时，进入 AP 模式");
            esp_wifi_disconnect();
            esp_wifi_stop();  // 清除配置
        }
    } else {
        ESP_LOGI(TAG, "无 WiFi 配置，进入 AP 模式");
    }

    // 5. 启动 AP 模式（如果未连接）
    if (!connected) {
        esp_wifi_disconnect();
        esp_wifi_stop();
        vTaskDelay(pdMS_TO_TICKS(100));
        ESP_ERROR_CHECK(wifi_config_start_ap());

        ESP_LOGI(TAG, "=================================");
        ESP_LOGI(TAG, "手机连接 WiFi: ESP32-MouseTool");
        ESP_LOGI(TAG, "浏览器访问：http://192.168.4.1");
        ESP_LOGI(TAG, "=================================");
    } else {
        char ip_str[32];
        wifi_config_get_ip(ip_str, sizeof(ip_str));
        ESP_LOGI(TAG, "=================================");
        ESP_LOGI(TAG, "ESP32 已连接到 WiFi");
        ESP_LOGI(TAG, "浏览器访问：http://%s", ip_str);
        ESP_LOGI(TAG, "=================================");
    }

    // 6. 启动 HTTP 服务器
    ESP_ERROR_CHECK(http_server_start());
    ESP_ERROR_CHECK(http_server_register_handlers());

    ESP_LOGI(TAG, "系统初始化完成");
}
