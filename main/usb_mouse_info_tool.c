/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "nvs_flash.h"
#include "usb/usb_host.h"
#include "usb/hid_host.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/ip_addr.h"

static const char *TAG = "MOUSE_TOOL";

// ==================== 版本信息 ====================
#define VERSION_MAJOR   1
#define VERSION_MINOR   0
#define VERSION_PATCH   0
#define VERSION_STRING  "1.0.0"

// ==================== 配置 ====================
#define AP_SSID             "ESP32-MouseTool"
#define AP_PASSWORD         ""
#define AP_MAX_CONN         4
#define WIFI_MAX_RETRY      5

#define NVS_NAMESPACE       "mouse_tool"
#define NVS_KEY_ADMIN_USER  "admin_user"
#define NVS_KEY_ADMIN_PASS  "admin_pass"
#define NVS_KEY_WIFI_SSID   "wifi_ssid"
#define NVS_KEY_WIFI_PASS   "wifi_pass"
#define NVS_KEY_CONFIGURED  "is_configured"

// ==================== 全局变量 ====================
static EventGroupHandle_t s_wifi_event_group;
static const int WIFI_CONNECTED_BIT = BIT0;
static int s_retry_count = 0;
static char s_ip_address[32] = "192.168.35.1";
static httpd_handle_t s_server = NULL;

// WiFi 扫描结果缓存（启动时扫描）
static wifi_ap_record_t s_scan_cache[20];
static uint16_t s_scan_count = 0;

// ==================== NVS 函数 ====================
static bool nvs_is_configured(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return false;
    
    uint8_t configured;
    esp_err_t err = nvs_get_u8(h, NVS_KEY_CONFIGURED, &configured);
    nvs_close(h);
    return (err == ESP_OK && configured == 1);
}

static void nvs_set_configured(bool configured)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, NVS_KEY_CONFIGURED, configured ? 1 : 0);
        nvs_commit(h);
        nvs_close(h);
    }
}

static esp_err_t nvs_set_admin_creds(const char *user, const char *pass)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return ESP_FAIL;
    
    esp_err_t err = nvs_set_str(h, NVS_KEY_ADMIN_USER, user);
    if (err == ESP_OK) err = nvs_set_str(h, NVS_KEY_ADMIN_PASS, pass);
    if (err == ESP_OK) nvs_commit(h);
    nvs_close(h);
    return err;
}

static esp_err_t nvs_set_wifi_creds(const char *ssid, const char *pass)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return ESP_FAIL;
    
    esp_err_t err = nvs_set_str(h, NVS_KEY_WIFI_SSID, ssid);
    if (err == ESP_OK) err = nvs_set_str(h, NVS_KEY_WIFI_PASS, pass);
    if (err == ESP_OK) nvs_commit(h);
    nvs_close(h);
    return err;
}

static bool nvs_get_wifi_creds(char *ssid, size_t ssid_size, char *pass, size_t pass_size)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return false;
    
    size_t len = ssid_size;
    if (nvs_get_str(h, NVS_KEY_WIFI_SSID, ssid, &len) != ESP_OK) {
        nvs_close(h);
        return false;
    }
    
    len = pass_size;
    if (nvs_get_str(h, NVS_KEY_WIFI_PASS, pass, &len) != ESP_OK) {
        nvs_close(h);
        return false;
    }
    
    nvs_close(h);
    return true;
}

// ==================== WiFi 事件处理 ====================
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_AP_STACONNECTED) {
            wifi_event_ap_staconnected_t *event = (wifi_event_ap_staconnected_t *)event_data;
            ESP_LOGI(TAG, "设备连接 AP");
        } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
            ESP_LOGI(TAG, "设备断开 AP");
        } else if (event_id == WIFI_EVENT_STA_START) {
            esp_wifi_connect();
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            if (s_retry_count < WIFI_MAX_RETRY) {
                esp_wifi_connect();
                s_retry_count++;
            }
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        snprintf(s_ip_address, sizeof(s_ip_address), IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "STA 已连接，IP: %s", s_ip_address);
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

// ==================== 初始化 AP ====================
static void wifi_init_ap(void)
{
    // 1. 先初始化 WiFi 驱动
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    // 2. 创建 AP 网络接口
    esp_netif_create_default_wifi_ap();

    // 3. 配置 AP 的 IP 地址和 DHCP 服务器
    esp_netif_ip_info_t ip_info;
    IP4_ADDR(&ip_info.ip, 192, 168, 4, 1);      // AP 的 IP
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0); // 子网掩码
    IP4_ADDR(&ip_info.gw, 192, 168, 4, 1);      // 网关
    esp_netif_set_ip_info(esp_netif_get_handle_from_ifkey("WIFI_AP_DEF"), &ip_info);

    // 4. 配置为 AP+STA 混合模式（支持扫描）
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    
    // 配置 AP
    wifi_config_t wifi_config = {
        .ap = {
            .ssid = AP_SSID,
            .ssid_len = strlen(AP_SSID),
            .password = AP_PASSWORD,
            .max_connection = AP_MAX_CONN,
            .authmode = WIFI_AUTH_OPEN,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    
    // 配置 STA（空配置，不连接任何 AP）
    wifi_config_t sta_config = {0};
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_config));
    
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "AP+STA 已启动：%s (IP: 192.168.4.1)", AP_SSID);
}

// ==================== 初始化 STA ====================
static void wifi_init_sta(const char *ssid, const char *password)
{
    // 1. 先初始化 WiFi 驱动
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    // 2. 创建 STA 网络接口
    esp_netif_create_default_wifi_sta();

    // 3. 配置并连接 STA
    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "正在连接 WiFi: %s", ssid);
}

// ==================== 扫描 WiFi ====================
static esp_err_t wifi_scan_ap(char *json_buf, size_t buf_size)
{
    // 使用启动时扫描的缓存结果
    if (s_scan_count == 0) {
        // 无缓存，返回空列表
        sprintf(json_buf, "{\"success\":true,\"aps\":[],\"note\":\"请重启设备以扫描 WiFi\"}");
        return ESP_OK;
    }

    // 构建 JSON
    char *p = json_buf;
    p += sprintf(p, "{\"success\":true,\"aps\":[");

    for (int i = 0; i < s_scan_count; i++) {
        if (i > 0) p += sprintf(p, ",");
        p += sprintf(p, "{\"ssid\":\"%s\",\"rssi\":%d}", 
                     s_scan_cache[i].ssid, 
                     s_scan_cache[i].rssi);
    }

    p += sprintf(p, "]}");
    return ESP_OK;
}

// ==================== HTML 页面 ====================
static const char INDEX_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 配网工具</title>
<style>
body{font-family:Arial;background:#1a1a2e;color:#eee;padding:20px;}
.panel{background:rgba(255,255,255,0.05);border-radius:12px;padding:20px;margin:20px auto;max-width:600px;}
h1,h2{color:#00d9ff;}
.btn{background:#00d9ff;color:#fff;border:none;padding:10px 20px;border-radius:6px;cursor:pointer;margin:5px;}
.form-group{margin:15px 0;}
.form-group label{display:block;margin-bottom:5px;color:#888;}
.form-group input{width:100%;padding:10px;border-radius:6px;border:1px solid #444;background:#222;color:#fff;}
.wifi-item{padding:15px;border-bottom:1px solid #333;cursor:pointer;}
.wifi-item:hover{background:#16213e;}
#alert{padding:15px;margin:10px 0;border-radius:6px;display:none;font-weight:bold;}
.success{background:#00aa00;color:#fff;} .error{background:#aa0000;color:#fff;}
.info{background:#0066cc;color:#fff;}
.progress{border:3px solid #f3f3f3;border-top:3px solid #00d9ff;border-radius:50%;width:40px;height:40px;animation:spin 1s linear infinite;margin:20px auto;}
@keyframes spin{0%{transform:rotate(0deg)}100%{transform:rotate(360deg)}}
</style></head><body>
<h1>📡 ESP32 配网工具</h1>
<div id="access-info" class="panel" style="display:none;text-align:center;">
<p>📶 当前访问地址：<strong id="current-url"></strong></p>
</div>
<div id="alert"></div>
<div id="setup-panel" class="panel" style="display:none;">
<h2>🔐 首次配置 - 设置管理员账号</h2>
<div class="form-group"><label>用户名</label><input type="text" id="admin-user" placeholder="输入用户名"></div>
<div class="form-group"><label>密码</label><input type="password" id="admin-pass" placeholder="输入密码"></div>
<button class="btn" onclick="setupAdmin()">💾 保存配置</button>
</div>
<div id="wifi-panel" class="panel" style="display:none;">
<h2>📡 配置 WiFi 连接</h2>

<!-- 添加提示框 -->
<div class="alert info" style="background:#0066cc;padding:15px;border-radius:6px;margin-bottom:15px;">
ℹ️ 以下是设备启动时扫描到的 WiFi 列表
<br>
如需刷新列表，请重启设备（断电后重新上电）
</div>

<div id="wifi-list"></div>
<div class="form-group"><label>WiFi 名称</label><input type="text" id="wifi-ssid" placeholder="输入 WiFi 名称"></div>
<div class="form-group"><label>WiFi 密码</label><input type="password" id="wifi-password" placeholder="输入 WiFi 密码"></div>
<button class="btn" onclick="connectWifi()">📶 连接 WiFi</button>
</div>
<div id="main-panel" class="panel" style="display:none;">
<h2>✅ 配置完成</h2>
<p>ESP32 已连接到 WiFi</p>
<p>IP 地址：<strong id="sta-ip">-</strong></p>
<p style="margin-top:20px;color:#888;">现在可以关闭此页面，后续可通过此 IP 访问管理界面</p>
</div>
<div id="loading" style="display:none;text-align:center;padding:40px;">
<div class="progress"></div>
<p id="loading-text">正在处理...</p>
</div>
<script>
window.onload=function(){
var currentUrl=window.location.hostname;
document.getElementById('current-url').textContent=currentUrl;
document.getElementById('access-info').style.display='block';
checkSetup()};
function checkSetup(){fetch('/api/is_setup').then(r=>r.json()).then(d=>{
if(!d.admin_configured){showPanel('setup');}
else if(!d.wifi_configured){showPanel('wifi');}
else{showPanel('main');document.getElementById('sta-ip').textContent=location.hostname;}})}
function showPanel(name){['setup','wifi','main'].forEach(n=>{
var p=document.getElementById(n+'-panel');if(p)p.style.display=(n===name)?'block':'none';});}
function showAlert(msg,type){var a=document.getElementById('alert');
a.textContent=msg;a.className='alert '+type;a.style.display='block';
if(type==='success'){setTimeout(function(){a.style.display='none';},5000);}}
function showLoading(text){document.getElementById('loading-text').textContent=text;
document.getElementById('loading').style.display='block';
['setup','wifi','main','access-info'].forEach(function(id){var e=document.getElementById(id+'-panel');
if(e)e.style.display='none';document.getElementById('alert').style.display='none';});}
function hideLoading(){document.getElementById('loading').style.display='none';}
function setupAdmin(){var u=document.getElementById('admin-user').value;var p=document.getElementById('admin-pass').value;
if(!u||!p){showAlert('❌ 请输入用户名和密码','error');return;}
showLoading('正在保存配置...');
fetch('/api/setup_admin',{method:'POST',headers:{'Content-Type':'application/json'},
body:JSON.stringify({username:u,password:p})})
.then(r=>r.json()).then(d=>{hideLoading();
if(d.success){showAlert('✅ 配置成功！正在跳转到 WiFi 配置页面...','success');
setTimeout(function(){showPanel('wifi');},1500);}
else{showAlert('❌ 失败：'+d.message,'error');}}).catch(function(e){hideLoading();
showAlert('❌ 网络错误：'+e,'error');});}
function scanWifi(){var listDiv=document.getElementById('wifi-list');
listDiv.innerHTML='<div style="padding:20px;text-align:center;">🔍 扫描中...</div>';
fetch('/api/scan_wifi').then(r=>r.json()).then(d=>{
if(d.success&&d.aps.length>0){var h='';d.aps.forEach(function(ap){
h+='<div class="wifi-item" onclick="selectWifi(\''+ap.ssid+'\')">'+ap.ssid+' (📶 '+ap.rssi+' dBm)</div>';});
listDiv.innerHTML=h;}
else if(d.error){listDiv.innerHTML='<div style="padding:20px;color:#ffaa00;">⚠️ '+d.error+'</div>';}
else{listDiv.innerHTML='<div style="padding:20px;text-align:center;">未找到 WiFi</div>';}})
.catch(function(e){document.getElementById('wifi-list').innerHTML=
'<div style="padding:20px;color:#ff4444;">❌ 扫描失败：'+e+'</div>';});}
function selectWifi(ssid){document.getElementById('wifi-ssid').value=ssid;}
function connectWifi(){var ssid=document.getElementById('wifi-ssid').value;var pass=document.getElementById('wifi-password').value;
if(!ssid){showAlert('❌ 请输入 WiFi 名称','error');return;}
showLoading('正在连接 WiFi: '+ssid+'...');
fetch('/api/connect_wifi',{method:'POST',headers:{'Content-Type':'application/json'},
body:JSON.stringify({ssid:ssid,password:pass||''})})
.then(r=>r.json()).then(d=>{hideLoading();
if(d.success){showAlert('✅ 正在连接 WiFi，请稍候...','success');
setTimeout(function(){location.reload();},3000);}
else{showAlert('❌ 失败：'+d.message,'error');}}).catch(function(e){hideLoading();
showAlert('❌ 网络错误：'+e,'error');});}
</script></body></html>
)rawliteral";

// ==================== HTTP 处理函数 ====================
static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
}

static esp_err_t api_is_setup_handler(httpd_req_t *req)
{
    bool configured = nvs_is_configured();
    char ssid[33];
    size_t len = sizeof(ssid);
    bool wifi_configured = false;
    bool admin_configured = false;

    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) == ESP_OK) {
        // 检查 WiFi 配置
        wifi_configured = (nvs_get_str(h, NVS_KEY_WIFI_SSID, ssid, &len) == ESP_OK);
        
        // 检查管理员配置
        char admin_user[33];
        size_t admin_len = sizeof(admin_user);
        admin_configured = (nvs_get_str(h, NVS_KEY_ADMIN_USER, admin_user, &admin_len) == ESP_OK);
        
        nvs_close(h);
    }

    // 如果 NVS 标记已配置但管理员账号不存在，重置配置标记
    if (configured && !admin_configured) {
        nvs_set_configured(false);
        configured = false;
    }

    char resp[128];
    snprintf(resp, sizeof(resp), "{\"configured\":%s,\"wifi_configured\":%s,\"admin_configured\":%s}",
             configured ? "true" : "false", 
             wifi_configured ? "true" : "false",
             admin_configured ? "true" : "false");

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, resp, strlen(resp));
}

static esp_err_t api_setup_admin_handler(httpd_req_t *req)
{
    char buf[256];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    char *user = strstr(buf, "\"username\"");
    char *pass = strstr(buf, "\"password\"");
    
    if (!user || !pass) {
        httpd_resp_set_type(req, "application/json");
        return httpd_resp_send(req, "{\"success\":false}", 20);
    }

    char username[33] = {0}, password[65] = {0};
    sscanf(user, "\"username\":\"%32[^\"]", username);
    sscanf(pass, "\"password\":\"%64[^\"]", password);

    esp_err_t err = nvs_set_admin_creds(username, password);
    if (err == ESP_OK) nvs_set_configured(true);

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, err == ESP_OK ? "{\"success\":true}" : "{\"success\":false}", 17);
}

static esp_err_t api_scan_wifi_handler(httpd_req_t *req)
{
    char json_buf[2048];
    wifi_scan_ap(json_buf, sizeof(json_buf));
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, json_buf, strlen(json_buf));
}

static esp_err_t api_connect_wifi_handler(httpd_req_t *req)
{
    char buf[512];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    char ssid[33] = {0}, password[65] = {0};
    sscanf(buf, "\"ssid\":\"%32[^\"]", ssid);
    sscanf(buf, "\"password\":\"%64[^\"]", password);

    nvs_set_wifi_creds(ssid, password);
    wifi_init_sta(ssid, password);

    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, "{\"success\":true}", 17);
}

// ==================== 启动服务器 ====================
static void start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 5;

    ESP_ERROR_CHECK(httpd_start(&s_server, &config));

    httpd_uri_t index_uri = {"/", HTTP_GET, index_handler, NULL};
    httpd_uri_t api_is_setup_uri = {"/api/is_setup", HTTP_GET, api_is_setup_handler, NULL};
    httpd_uri_t api_setup_admin_uri = {"/api/setup_admin", HTTP_POST, api_setup_admin_handler, NULL};
    httpd_uri_t api_scan_wifi_uri = {"/api/scan_wifi", HTTP_GET, api_scan_wifi_handler, NULL};
    httpd_uri_t api_connect_wifi_uri = {"/api/connect_wifi", HTTP_POST, api_connect_wifi_handler, NULL};

    httpd_register_uri_handler(s_server, &index_uri);
    httpd_register_uri_handler(s_server, &api_is_setup_uri);
    httpd_register_uri_handler(s_server, &api_setup_admin_uri);
    httpd_register_uri_handler(s_server, &api_scan_wifi_uri);
    httpd_register_uri_handler(s_server, &api_connect_wifi_uri);

    ESP_LOGI(TAG, "Web 服务器已启动");
}

// ==================== 主程序 ====================
void app_main(void)
{
    ESP_LOGI(TAG, "=================================");
    ESP_LOGI(TAG, "ESP32 配网工具 v%s", VERSION_STRING);
    ESP_LOGI(TAG, "=================================");

    // 1. 初始化 NVS
    ESP_ERROR_CHECK(nvs_flash_init());

    // 2. 初始化网络接口
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 3. 创建事件组
    s_wifi_event_group = xEventGroupCreate();

    // 4. 初始化 WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    bool connected = false;

    // 5. 检查 WiFi 配置
    wifi_config_t wifi_config = {0};
    esp_wifi_get_config(WIFI_IF_STA, &wifi_config);
    bool has_config = (strlen((char*)wifi_config.sta.ssid) > 0);

    if (has_config) {
        // 步骤 A: 尝试连接
        ESP_LOGI(TAG, "检测到 WiFi 配置：%s", wifi_config.sta.ssid);
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
        ESP_ERROR_CHECK(esp_wifi_start());

        // 等待连接（最多 5 秒）
        ESP_LOGI(TAG, "正在连接 WiFi...");
        vTaskDelay(pdMS_TO_TICKS(3000));  // 简单延迟等待
        
        // 检查是否获取到 IP
        esp_netif_ip_info_t ip_info;
        if (esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), &ip_info) == ESP_OK && ip_info.ip.addr != 0) {
            ESP_LOGI(TAG, "WiFi 连接成功，IP: " IPSTR, IP2STR(&ip_info.ip));
            snprintf(s_ip_address, sizeof(s_ip_address), IPSTR, IP2STR(&ip_info.ip));
            connected = true;
        } else {
            ESP_LOGW(TAG, "WiFi 连接失败，进入扫描模式");
            esp_wifi_disconnect();
        }
    }

    if (!connected) {
        // 步骤 B: 扫描 WiFi
        ESP_LOGI(TAG, "启动 WiFi 扫描...");
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_start());

        vTaskDelay(pdMS_TO_TICKS(500));  // 等待 WiFi 启动

        // 扫描
        wifi_scan_config_t scan_config = {
            .ssid = NULL,
            .bssid = NULL,
            .channel = 0,
            .scan_type = WIFI_SCAN_TYPE_ACTIVE,
            .scan_time = {
                .active = {
                    .min = 100,
                    .max = 200,
                },
            },
        };
        ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, true));

        // 获取结果并保存到缓存
        uint16_t number = 20;
        wifi_ap_record_t ap_records[20];
        ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&number, ap_records));

        // 保存到全局缓存
        s_scan_count = (number > 20) ? 20 : number;
        memcpy(s_scan_cache, ap_records, sizeof(wifi_ap_record_t) * s_scan_count);

        // 打印扫描结果
        ESP_LOGI(TAG, "扫描完成，找到 %d 个 WiFi", s_scan_count);
        for (int i = 0; i < s_scan_count; i++) {
            ESP_LOGI(TAG, "  - %s (RSSI: %d)", s_scan_cache[i].ssid, s_scan_cache[i].rssi);
        }

        // 切换到 AP 模式
        wifi_config_t ap_config = {
            .ap = {
                .ssid = AP_SSID,
                .ssid_len = strlen(AP_SSID),
                .password = AP_PASSWORD,
                .max_connection = AP_MAX_CONN,
                .authmode = WIFI_AUTH_OPEN,
            },
        };
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));

        ESP_LOGI(TAG, "AP 已启动：%s (IP: 192.168.4.1)", AP_SSID);

        // 打印访问地址
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_netif_ip_info_t ap_ip_info;
        if (esp_netif_get_ip_info(esp_netif_get_handle_from_ifkey("WIFI_AP_DEF"), &ap_ip_info) == ESP_OK) {
            char ip_str[32];
            snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ap_ip_info.ip));
            ESP_LOGI(TAG, "=================================");
            ESP_LOGI(TAG, "手机连接 WiFi: ESP32-MouseTool");
            ESP_LOGI(TAG, "浏览器访问：http://%s", ip_str);
            ESP_LOGI(TAG, "=================================");
        }
    } else {
        // 已连接
        ESP_LOGI(TAG, "WiFi 已连接，IP: %s", s_ip_address);
    }

    // 6. 启动 Web 服务器
    start_webserver();
}
