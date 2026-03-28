/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "nvs_storage.h"
#include "esp_log.h"
#include "nvs_flash.h"

static const char *TAG = "NVS_STORAGE";

esp_err_t nvs_storage_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS 分区已满或版本不匹配，擦除 NVS");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS 初始化失败：%s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "NVS 初始化成功");
    return ESP_OK;
}

bool nvs_is_configured(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }

    uint8_t configured;
    esp_err_t err = nvs_get_u8(h, NVS_KEY_CONFIGURED, &configured);
    nvs_close(h);
    
    return (err == ESP_OK && configured == 1);
}

void nvs_set_configured(bool configured)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, NVS_KEY_CONFIGURED, configured ? 1 : 0);
        nvs_commit(h);
        nvs_close(h);
        ESP_LOGI(TAG, "配置状态已设置为：%d", configured);
    }
}

esp_err_t nvs_get_admin_creds(char *user, size_t user_size, char *hash, size_t hash_size)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        ESP_LOGE(TAG, "打开 NVS 命名空间失败");
        return ESP_ERR_NOT_FOUND;
    }

    size_t len = user_size;
    esp_err_t err = nvs_get_str(h, NVS_KEY_ADMIN_USER, user, &len);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "读取用户名失败：%s, len=%d", esp_err_to_name(err), len);
        nvs_close(h);
        return err;
    }
    ESP_LOGI(TAG, "[NVS 读取] 用户名='%s', 长度=%d", user, len);

    len = hash_size;
    ESP_LOGI(TAG, "[NVS 读取] 读取密码哈希，缓冲区大小=%d", hash_size);
    err = nvs_get_str(h, NVS_KEY_ADMIN_HASH, hash, &len);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "读取密码哈希失败：%s, 实际长度=%d, 缓冲区大小=%d", esp_err_to_name(err), len, hash_size);
    } else {
        ESP_LOGI(TAG, "[NVS 读取] 密码哈希成功，实际长度=%d", len);
        ESP_LOGI(TAG, "[NVS 读取] 密码哈希='%s'", hash);
    }
    nvs_close(h);

    return err;
}

esp_err_t nvs_set_admin_creds(const char *user, const char *password_hash)
{
    ESP_LOGI(TAG, "[NVS 保存] 准备保存管理员账号");
    ESP_LOGI(TAG, "[NVS 保存] 用户名='%s'", user);
    ESP_LOGI(TAG, "[NVS 保存] 密码哈希='%s'", password_hash);
    ESP_LOGI(TAG, "[NVS 保存] 密码哈希长度=%d", strlen(password_hash));
    
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGE(TAG, "[NVS 保存] 打开 NVS 命名空间失败");
        return ESP_FAIL;
    }

    esp_err_t err = nvs_set_str(h, NVS_KEY_ADMIN_USER, user);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "[NVS 保存] 用户名写入成功");
        err = nvs_set_str(h, NVS_KEY_ADMIN_HASH, password_hash);
    }
    if (err == ESP_OK) {
        nvs_commit(h);
        ESP_LOGI(TAG, "[NVS 保存] 管理员账号已保存");
    } else {
        ESP_LOGE(TAG, "[NVS 保存] 保存失败：%s", esp_err_to_name(err));
    }
    nvs_close(h);

    return err;
}

bool nvs_get_wifi_creds(char *ssid, size_t ssid_size, char *pass, size_t pass_size)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }

    size_t len = ssid_size;
    esp_err_t err = nvs_get_str(h, NVS_KEY_WIFI_SSID, ssid, &len);
    if (err != ESP_OK) {
        nvs_close(h);
        return false;
    }

    len = pass_size;
    err = nvs_get_str(h, NVS_KEY_WIFI_PASS, pass, &len);
    nvs_close(h);
    
    return (err == ESP_OK);
}

esp_err_t nvs_set_wifi_creds(const char *ssid, const char *pass)
{
    // 验证 SSID 有效性
    if (ssid == NULL || strlen(ssid) == 0 || strlen(ssid) > 32) {
        ESP_LOGE(TAG, "[NVS 保存] SSID 无效 (NULL 或长度问题)");
        return ESP_ERR_INVALID_ARG;
    }

    // 验证 SSID 是否为可打印字符，并打印每个字符的 ASCII 码
    ESP_LOGI(TAG, "[NVS 保存] 验证 SSID 字符：'%s' (长度=%d)", ssid, strlen(ssid));
    for (int i = 0; i < strlen(ssid); i++) {
        ESP_LOGI(TAG, "[NVS 保存]   字符 [%d]: '%c' (ASCII=%d)", i, ssid[i], ssid[i]);
        if (ssid[i] < 32 || ssid[i] > 126) {
            ESP_LOGE(TAG, "[NVS 保存] SSID 包含非法字符：位置 %d, ASCII=%d", i, ssid[i]);
            return ESP_ERR_INVALID_ARG;
        }
    }

    ESP_LOGI(TAG, "[NVS 保存] 准备保存 WiFi 配置");
    ESP_LOGI(TAG, "[NVS 保存] ssid='%s' (长度=%d)", ssid, strlen(ssid));
    ESP_LOGI(TAG, "[NVS 保存] pass 长度=%d", strlen(pass));

    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGE(TAG, "[NVS 保存] 打开 NVS 命名空间失败");
        return ESP_FAIL;
    }

    esp_err_t err = nvs_set_str(h, NVS_KEY_WIFI_SSID, ssid);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "[NVS 保存] SSID 写入成功");
        err = nvs_set_str(h, NVS_KEY_WIFI_PASS, pass);
    }
    if (err == ESP_OK) {
        nvs_commit(h);
        ESP_LOGI(TAG, "[NVS 保存] WiFi 配置已保存：%s", ssid);
    } else {
        ESP_LOGE(TAG, "[NVS 保存] 保存失败：%s", esp_err_to_name(err));
    }
    nvs_close(h);

    return err;
}
