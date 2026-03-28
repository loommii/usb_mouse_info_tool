/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "auth_manager.h"
#include "nvs_storage.h"
#include "esp_log.h"

static const char *TAG = "AUTH_MANAGER";

esp_err_t auth_manager_init(void)
{
    ESP_LOGI(TAG, "认证管理器初始化完成");
    return ESP_OK;
}

bool auth_check_session(httpd_req_t *req)
{
    // 首先检查是否已配置管理员
    if (!nvs_is_configured()) {
        return false;
    }
    
    char cookie[256];
    size_t cookie_len = sizeof(cookie);
    esp_err_t err = httpd_req_get_cookie_val(req, "session", cookie, &cookie_len);
    
    if (err == ESP_OK && cookie_len > 0 && strcmp(cookie, "authenticated") == 0) {
        return true;
    }
    
    return false;
}

bool auth_verify_credentials(const char *username, const char *password_hash)
{
    char stored_user[33];
    char stored_hash[PASSWORD_HASH_BUF_LEN];  // 68 字节缓冲区（64+4 容错空间）

    ESP_LOGI(TAG, "[AUTH 验证] 开始验证凭据");
    ESP_LOGI(TAG, "[AUTH 验证] 输入用户名='%s'", username);
    ESP_LOGI(TAG, "[AUTH 验证] 输入密码哈希='%s' (长度=%d)", password_hash, strlen(password_hash));

    esp_err_t err = nvs_get_admin_creds(stored_user, sizeof(stored_user),
                                         stored_hash, sizeof(stored_hash));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "[AUTH 验证] 获取管理员凭据失败：%s", esp_err_to_name(err));
        ESP_LOGE(TAG, "[AUTH 验证] 缓冲区大小：%d (PASSWORD_HASH_BUF_LEN=%d)", sizeof(stored_hash), PASSWORD_HASH_BUF_LEN);
        return false;
    }

    ESP_LOGI(TAG, "[AUTH 验证] 存储的用户名='%s'", stored_user);
    ESP_LOGI(TAG, "[AUTH 验证] 存储的密码哈希='%s' (长度=%d)", stored_hash, strlen(stored_hash));

    // 比对用户名和密码哈希
    if (strcmp(username, stored_user) == 0 && strcmp(password_hash, stored_hash) == 0) {
        ESP_LOGI(TAG, "[AUTH 验证] 用户 '%s' 认证成功", username);
        return true;
    } else {
        ESP_LOGW(TAG, "[AUTH 验证] 用户 '%s' 认证失败", username);
        ESP_LOGW(TAG, "[AUTH 验证] 用户名匹配：%d", strcmp(username, stored_user) == 0);
        ESP_LOGW(TAG, "[AUTH 验证] 密码哈希匹配：%d", strcmp(password_hash, stored_hash) == 0);
        return false;
    }
}

esp_err_t auth_create_session(httpd_req_t *req)
{
    // 直接使用字符串字面量，避免栈缓冲区和 snprintf 潜在问题
    const char *cookie_str = "session=authenticated; Max-Age=86400; Path=/";
    
    ESP_LOGI(TAG, "设置 Cookie: %s", cookie_str);

    esp_err_t err = httpd_resp_set_hdr(req, "Set-Cookie", cookie_str);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "设置 Cookie 失败：%s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "会话已创建");
    return ESP_OK;
}

esp_err_t auth_destroy_session(httpd_req_t *req)
{
    esp_err_t err = httpd_resp_set_hdr(req, "Set-Cookie", "session=; Max-Age=0; Path=/");
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "清除 Cookie 失败：%s", esp_err_to_name(err));
        return err;
    }
    
    ESP_LOGI(TAG, "会话已销毁");
    return ESP_OK;
}
