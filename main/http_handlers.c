/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "http_handlers.h"
#include "auth_manager.h"
#include "nvs_storage.h"
#include "wifi_config.h"
#include "json_converters.h"
#include "cJSON.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

// WiFi 扫描缓存（从 app_main 导入）
extern wifi_ap_record_t g_scan_cache[];
extern uint16_t g_scan_count;

static const char *TAG = "HTTP_HANDLERS";

// ==================== 辅助函数 ====================

/**
 * @brief 打印完整的 HTTP 请求信息（包括请求头）
 */
static void log_http_request(httpd_req_t *req)
{
    // 使用新的 JSON 转换工具
    log_http_request_json(req);
}

/**
 * @brief 打印 JSON 格式的日志
 */
static void log_json(const char *event, const char *key1, const char *val1, 
                     const char *key2, const char *val2, const char *key3, const char *val3)
{
    cJSON *log = cJSON_CreateObject();
    cJSON_AddStringToObject(log, "event", event);
    if (key1 && val1) cJSON_AddStringToObject(log, key1, val1);
    if (key2 && val2) cJSON_AddStringToObject(log, key2, val2);
    if (key3 && val3) cJSON_AddStringToObject(log, key3, val3);
    
    char *log_str = cJSON_PrintUnformatted(log);
    ESP_LOGI(TAG, "JSON_LOG: %s", log_str);
    
    free(log_str);
    cJSON_Delete(log);
}

/**
 * @brief 统一发送 HTTP 响应（带日志）
 * @param req HTTP 请求
 * @param success 是否成功
 * @param message 消息内容
 * @param extra_key1 额外字段 1 的键
 * @param extra_val1 额外字段 1 的值
 * @param extra_key2 额外字段 2 的键
 * @param extra_val2 额外字段 2 的值
 * @param set_cookie 是否设置 Cookie（session=authenticated）
 * @return esp_err_t 发送结果
 */
static esp_err_t send_response(httpd_req_t *req, bool success, const char *message,
                               const char *extra_key1, const char *extra_val1,
                               const char *extra_key2, const char *extra_val2,
                               bool set_cookie)
{
    // 创建响应 JSON
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "success", success);
    cJSON_AddStringToObject(resp, "message", message);
    
    // 添加额外字段
    if (extra_key1 && extra_val1) {
        cJSON_AddStringToObject(resp, extra_key1, extra_val1);
    }
    if (extra_key2 && extra_val2) {
        cJSON_AddStringToObject(resp, extra_key2, extra_val2);
    }
    
    char *resp_str = cJSON_PrintUnformatted(resp);
    size_t resp_len = strlen(resp_str);
    
    // 打印响应日志
    log_json("http_response", "success", success ? "true" : "false", 
             "message", message, "body", resp_str);
    ESP_LOGI(TAG, "[HTTP 响应] %s", resp_str);
    
    // 设置响应头
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    
    // 设置 Cookie（如果需要）
    if (set_cookie) {
        const char *cookie_str = "session=authenticated; Max-Age=86400; Path=/";
        ESP_LOGI(TAG, "设置 Cookie: %s", cookie_str);
        httpd_resp_set_hdr(req, "Set-Cookie", cookie_str);
    }
    
    // 发送响应
    ESP_LOGI(TAG, "[HTTP 响应] 发送响应，长度=%d", resp_len);
    esp_err_t err = httpd_resp_send(req, resp_str, resp_len);
    
    // 清理内存
    free(resp_str);
    cJSON_Delete(resp);
    
    // 记录发送结果
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "发送响应失败：%s", esp_err_to_name(err));
        log_json("http_error", "error", "发送响应失败", "err", esp_err_to_name(err), NULL, NULL);
    } else {
        ESP_LOGI(TAG, "发送响应成功");
    }
    
    return err;
}

/**
 * @brief 发送重定向响应
 * @param req HTTP 请求
 * @param location 重定向目标
 * @return esp_err_t 发送结果
 */
static esp_err_t send_redirect(httpd_req_t *req, const char *location)
{
    ESP_LOGI(TAG, "[HTTP 响应] 重定向到：%s", location);
    log_json("http_redirect", "location", location, NULL, NULL, NULL, NULL);
    
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", location);
    esp_err_t err = httpd_resp_send(req, NULL, 0);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "发送重定向失败：%s", esp_err_to_name(err));
    }
    
    return err;
}

/**
 * @brief 发送 HTML 响应
 * @param req HTTP 请求
 * @param html HTML 内容
 * @param html_len HTML 长度
 * @return esp_err_t 发送结果
 */
static esp_err_t send_html(httpd_req_t *req, const char *html, size_t html_len)
{
    ESP_LOGI(TAG, "[HTTP 响应] 发送 HTML，长度=%d", html_len);
    log_json("http_response", "type", "html", "size", NULL, NULL, NULL);
    
    httpd_resp_set_type(req, "text/html");
    esp_err_t err = httpd_resp_send(req, html, html_len);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "发送 HTML 失败：%s", esp_err_to_name(err));
    }
    
    return err;
}

// ==================== HTML 页面 ====================

static const char LOGIN_HTML[] = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 配网工具 - 登录</title>
<style>body{font-family:Arial;background:#1a1a2e;color:#eee;padding:20px;display:flex;justify-content:center;align-items:center;min-height:100vh;margin:0}
.panel{background:rgba(255,255,255,0.05);border-radius:12px;padding:30px;width:100%;max-width:400px}h1{color:#00d9ff;text-align:center;margin-bottom:30px}
.form-group{margin:20px 0}.form-group label{display:block;margin-bottom:8px;color:#888}.form-group input{width:100%;padding:12px;border-radius:6px;
border:1px solid #444;background:#222;color:#fff;box-sizing:border-box}.btn{background:#00d9ff;color:#fff;border:none;padding:12px 24px;border-radius:6px;
cursor:pointer;width:100%;font-size:16px;margin-top:10px}.btn:hover{background:#00b8cc}#alert{padding:12px;margin-bottom:20px;border-radius:6px;display:none;
text-align:center}.success{background:#00aa00}.error{background:#aa0000}.info{background:#0066cc}</style></head><body>
<div class="panel"><h1>📡 ESP32 配网工具</h1><div id="alert"></div>
<form onsubmit="return login(event)"><div class="form-group"><label>用户名</label>
<input type="text" id="username" required placeholder="输入用户名"></div>
<div class="form-group"><label>密码</label><input type="password" id="password" required placeholder="输入密码"></div>
<button type="submit" class="btn">登录</button></form></div>
<script>function showAlert(msg,type){var a=document.getElementById('alert');a.textContent=msg;a.className=type;a.style.display='block';void a.offsetWidth;}
function sha256(n){function r(n,r){return n>>>r|n<<32-r}var t=[],e=[],o=[],i=0;n=unescape(encodeURIComponent(n));for(var u=0;u<n.length;u++)t[u>>2]|=(n.charCodeAt(u)&255)<<24-8*(u%4);t[n.length>>2]|=128<<24-8*(n.length%4);for(var u=16;u<=79;u++)t[u]=r(t[u-3]^t[u-8]^t[u-14]^t[u-16],1);e[0]=1732584193,e[1]=4023233417,e[2]=2562383102,e[3]=271733878,e[4]=3285377520,e[5]=1541459225,e[6]=1838426051,e[7]=2431080142;for(var u=0;u<80;u++){var f=e[4]&e[5]|~e[4]&e[6],c=e[0]&e[1]|e[0]&e[2]|e[1]&e[2],h=r(e[0],2)^r(e[0],13)^r(e[0],22),a=r(e[4],6)^r(e[4],11)^r(e[4],25),s=u<20?1518500249:u<40?1859775393:u<60?2400959708:3395469782,v=a+f+s+t[u]+(r(e[7],30)|e[7]<<2);e[7]=e[6],e[6]=e[5],e[5]=e[4],e[4]=e[3]+v>>>0,e[3]=e[2],e[2]=e[1],e[1]=e[0],e[0]=v+h+c>>>0}for(var u=0;u<8;u++)e[u]=(e[u]+(u<8?e[u]:0))>>>0;for(var u=0;u<8;u++)for(var l=3;l>=0;l--)o.push(String.fromCharCode(e[u]>>>8*(3-l)&255));return o.map(function(n){return n.charCodeAt(0).toString(16).padStart(2,'0')}).join('')}
async function login(e){e.preventDefault();var u=document.getElementById('username').value,p=document.getElementById('password').value;
if(!u||!p){showAlert('❌ 请输入用户名和密码','error');return false;}
try{showAlert('📡 登录中...','info');const hashHex=sha256(p);
console.log('登录请求：用户='+u+', 密码哈希='+hashHex);
const response=await fetch('/api/login',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({username:u,password:hashHex})});
console.log('HTTP 状态码:',response.status);
const text=await response.text();
console.log('原始响应:',text);
let d;try{d=JSON.parse(text);}catch(err){console.error('JSON 解析失败:',err);showAlert('❌ 响应解析失败：'+err,'error');return false;}
console.log('解析后的响应:',d);console.log('d.success 类型:',typeof d.success,'值:',d.success);console.log('d.success===true:',d.success===true);console.log('d.success==true:',d.success==true);
if(d.success===true||d.success=='true'){showAlert('✅ 登录成功！正在跳转...','success');window.location.href='/admin';}
else{console.log('显示失败消息，d.message=',d.message);showAlert('❌ '+d.message,'error');}
}catch(e){console.error('登录错误:',e);showAlert('❌ 请求失败：'+e,'error');}return false;}</script></body></html>
)rawliteral";

static const char SETUP_HTML[] = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 配网工具 - 首次设置</title>
<style>body{font-family:Arial;background:#1a1a2e;color:#eee;padding:20px;display:flex;justify-content:center;align-items:center;min-height:100vh;margin:0}
.panel{background:rgba(255,255,255,0.05);border-radius:12px;padding:30px;width:100%;max-width:400px}h1{color:#00d9ff;text-align:center;margin-bottom:10px}
h2{color:#888;text-align:center;margin-bottom:30px;font-size:14px}.form-group{margin:20px 0}.form-group label{display:block;margin-bottom:8px;color:#888}
.form-group input{width:100%;padding:12px;border-radius:6px;border:1px solid #444;background:#222;color:#fff;box-sizing:border-box}
.btn{background:#00d9ff;color:#fff;border:none;padding:12px 24px;border-radius:6px;cursor:pointer;width:100%;font-size:16px;margin-top:10px}
.btn:hover{background:#00b8cc}#alert{padding:12px;margin-bottom:20px;border-radius:6px;display:none;text-align:center}
.success{background:#00aa00}.error{background:#aa0000}.info{background:#0066cc}</style></head><body>
<div class="panel"><h1>🔐 首次配置</h1><h2>设置管理员账号</h2><div id="alert"></div>
<form onsubmit="return setupAdmin(event)"><div class="form-group"><label>用户名</label>
<input type="text" id="username" required placeholder="输入用户名" minlength="3"></div>
<div class="form-group"><label>密码</label><input type="password" id="password" required placeholder="输入密码" minlength="6"></div>
<div class="form-group"><label>确认密码</label><input type="password" id="confirm_password" required placeholder="再次输入密码"></div>
<button type="submit" class="btn">保存配置</button></form></div>
<script>function showAlert(msg,type){var a=document.getElementById('alert');a.textContent=msg;a.className=type;a.style.display='block';void a.offsetWidth;}
function sha256(n){function r(n,r){return n>>>r|n<<32-r}var t=[],e=[],o=[],i=0;n=unescape(encodeURIComponent(n));for(var u=0;u<n.length;u++)t[u>>2]|=(n.charCodeAt(u)&255)<<24-8*(u%4);t[n.length>>2]|=128<<24-8*(n.length%4);for(var u=16;u<=79;u++)t[u]=r(t[u-3]^t[u-8]^t[u-14]^t[u-16],1);e[0]=1732584193,e[1]=4023233417,e[2]=2562383102,e[3]=271733878,e[4]=3285377520,e[5]=1541459225,e[6]=1838426051,e[7]=2431080142;for(var u=0;u<80;u++){var f=e[4]&e[5]|~e[4]&e[6],c=e[0]&e[1]|e[0]&e[2]|e[1]&e[2],h=r(e[0],2)^r(e[0],13)^r(e[0],22),a=r(e[4],6)^r(e[4],11)^r(e[4],25),s=u<20?1518500249:u<40?1859775393:u<60?2400959708:3395469782,v=a+f+s+t[u]+(r(e[7],30)|e[7]<<2);e[7]=e[6],e[6]=e[5],e[5]=e[4],e[4]=e[3]+v>>>0,e[3]=e[2],e[2]=e[1],e[1]=e[0],e[0]=v+h+c>>>0}for(var u=0;u<8;u++)e[u]=(e[u]+(u<8?e[u]:0))>>>0;for(var u=0;u<8;u++)for(var l=3;l>=0;l--)o.push(String.fromCharCode(e[u]>>>8*(3-l)&255));return o.map(function(n){return n.charCodeAt(0).toString(16).padStart(2,'0')}).join('')}
async function setupAdmin(e){e.preventDefault();var u=document.getElementById('username').value,p=document.getElementById('password').value;
var c=document.getElementById('confirm_password').value;if(p!==c){showAlert('❌ 两次密码不一致','error');return false;}
if(p.length<6){showAlert('❌ 密码至少 6 位','error');return false;}
try{showAlert('📡 保存中...','info');const hashHex=sha256(p);
const response=await fetch('/api/setup_admin',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({username:u,password:hashHex})});
const d=await response.json();if(d.success){showAlert('✅ 设置成功！正在跳转...','success');setTimeout(function(){window.location.href='/login';},1500);}
else{showAlert('❌ '+d.message,'error');}}catch(e){showAlert('❌ 请求失败：'+e,'error');}return false;}</script></body></html>
)rawliteral";

static const char ADMIN_HTML[] = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 配网工具 - 管理后台</title>
<style>body{font-family:Arial;background:#1a1a2e;color:#eee;padding:20px}.container{max-width:800px;margin:0 auto}
.header{display:flex;justify-content:space-between;align-items:center;margin-bottom:20px}h1{color:#00d9ff}
.panel{background:rgba(255,255,255,0.05);border-radius:12px;padding:20px;margin-bottom:20px}
.status{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:15px;margin-bottom:20px}
.status-item{background:rgba(0,217,255,0.1);border-radius:8px;padding:15px;text-align:center;border:1px solid rgba(0,217,255,0.2)}
.status-label{color:#888;font-size:12px;margin-bottom:5px}.status-value{color:#00d9ff;font-size:18px;font-weight:bold}
.btn{background:#00d9ff;color:#fff;border:none;padding:10px 20px;border-radius:6px;cursor:pointer;margin:5px}.btn:hover{background:#00b8cc}
.btn-scan{background:#00aa00}.btn-scan:hover{background:#008800}.wifi-list{max-height:300px;overflow-y:auto;margin:15px 0}
.wifi-item{padding:12px;border-bottom:1px solid #333;cursor:pointer;display:flex;justify-content:space-between;align-items:center}
.wifi-item:hover{background:#16213e}.wifi-ssid{font-weight:bold}.wifi-rssi{color:#888;font-size:12px}
.form-group{margin:15px 0}.form-group label{display:block;margin-bottom:8px;color:#888}
.form-group input{width:100%;padding:10px;border-radius:6px;border:1px solid #444;background:#222;color:#fff;box-sizing:border-box}
#alert{padding:15px;margin-bottom:20px;border-radius:6px;display:none;font-weight:bold;text-align:center}
.success{background:#00aa00}.error{background:#aa0000}.info{background:#0066cc}
.logout{background:#aa0000;color:#fff;border:none;padding:8px 16px;border-radius:6px;cursor:pointer;text-decoration:none;display:inline-block}
.logout:hover{background:#880000}</style></head><body>
<div class="container"><div class="header"><h1>📡 ESP32 配网工具</h1>
<a href="#" class="logout" onclick="logout();return false;">登出</a></div><div id="alert"></div>
<div class="panel"><h2>当前状态</h2><div class="status"><div class="status-item"><div class="status-label">模式</div>
<div class="status-value" id="wifi-mode">-</div></div><div class="status-item"><div class="status-label">IP 地址</div>
<div class="status-value" id="ip-address">-</div></div><div class="status-item"><div class="status-label">WiFi 名称</div>
<div class="status-value" id="wifi-ssid">-</div></div><div class="status-item"><div class="status-label">信号强度</div>
<div class="status-value" id="wifi-rssi">-</div></div></div></div>
<div class="panel" id="ap-panel" style="display:none"><h2>📡 配网模式</h2>
<p style="color:#888;margin-bottom:15px">以下是设备启动时扫描到的 WiFi 列表</p>
<div class="wifi-list" id="wifi-list-ap"></div><div class="form-group"><label>WiFi 密码</label>
<input type="password" id="wifi-pass-ap" placeholder="输入 WiFi 密码"></div>
<button class="btn" onclick="connectWifiAp()">💾 保存并重启</button></div>
<div class="panel" id="sta-panel" style="display:none"><h2>🔄 切换 WiFi</h2>
<button class="btn btn-scan" onclick="scanWifi()">🔍 扫描 WiFi</button>
<div class="wifi-list" id="wifi-list-sta" style="display:none"></div>
<div class="form-group" id="pass-group-sta" style="display:none"><label>新 WiFi 密码</label>
<input type="password" id="wifi-pass-sta" placeholder="输入 WiFi 密码"></div>
<button class="btn" id="btn-connect-sta" onclick="tryConnectWifi()" style="display:none">📡 尝试连接</button></div></div>
<script>var gSelectedAp=null;function showAlert(msg,type){var a=document.getElementById('alert');a.textContent=msg;a.className=type;a.style.display='block';void a.offsetWidth;setTimeout(function(){a.style.display='none';},8000);}
async function loadStatus(){try{const r=await fetch('/api/status');const d=await r.json();
if(d.mode==='AP'){document.getElementById('wifi-mode').textContent='AP 模式';document.getElementById('ip-address').textContent=d.ip||'192.168.4.1';
document.getElementById('wifi-ssid').textContent='-';document.getElementById('wifi-rssi').textContent='-';
document.getElementById('ap-panel').style.display='block';document.getElementById('sta-panel').style.display='none';loadWifiList('ap');}
else{document.getElementById('wifi-mode').textContent='STA 模式';document.getElementById('ip-address').textContent=d.ip||'-';
document.getElementById('wifi-ssid').textContent=d.ssid||'-';document.getElementById('wifi-rssi').textContent=d.rssi?d.rssi+' dBm':'-';
document.getElementById('ap-panel').style.display='none';document.getElementById('sta-panel').style.display='block';}}catch(e){showAlert('❌ 加载状态失败：'+e,'error');}}
async function loadWifiList(type){var listDiv=document.getElementById('wifi-list-'+type);listDiv.innerHTML='<div style="padding:20px;text-align:center;color:#888">📡 加载中...</div>';
try{const r=await fetch('/api/scan_wifi');const d=await r.json();
if(d.success&&d.aps&&d.aps.length>0){var h='';d.aps.forEach(function(ap){
h+='<div class="wifi-item" onclick="selectWifi(\''+type+'\',\''+ap.ssid+'\')"><span class="wifi-ssid">'+ap.ssid+'</span><span class="wifi-rssi">'+ap.rssi+' dBm</span></div>';});
listDiv.innerHTML=h;}else{listDiv.innerHTML='<div style="padding:20px;text-align:center;color:#888">未找到 WiFi</div>';}}
catch(e){listDiv.innerHTML='<div style="padding:20px;text-align:center;color:#aa0000">❌ 加载失败</div>';}}
function selectWifi(type,ssid){gSelectedAp={type:type,ssid:ssid};document.querySelectorAll('.wifi-item').forEach(function(el){el.style.background='';});
event.currentTarget.style.background='#0066cc';if(type==='ap'){}else{document.getElementById('pass-group-sta').style.display='block';
document.getElementById('btn-connect-sta').style.display='inline-block';}}
async function connectWifiAp(){if(!gSelectedAp||gSelectedAp.type!=='ap'){showAlert('❌ 请先选择 WiFi','error');return;}
var pass=document.getElementById('wifi-pass-ap').value||'';
try{showAlert('📡 正在保存配置，设备将重启...','info');
const response=await fetch('/api/connect_wifi',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:gSelectedAp.ssid,password:pass})});
const d=await response.json();
if(d.success){showAlert('✅ 保存成功，设备重启中...','success');setTimeout(function(){location.reload();},5000);}
else{showAlert('❌ 失败：'+d.message,'error');}}catch(e){showAlert('❌ 网络错误：'+e,'error');}}
function scanWifi(){document.getElementById('wifi-list-sta').style.display='block';loadWifiList('sta');}
async function tryConnectWifi(){if(!gSelectedAp||gSelectedAp.type!=='sta'){showAlert('❌ 请先选择 WiFi','error');return;}
var pass=document.getElementById('wifi-pass-sta').value||'';
try{showAlert('📡 正在尝试连接新 WiFi...','info');
const response=await fetch('/api/try_connect',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:gSelectedAp.ssid,password:pass})});
const d=await response.json();
if(d.success&&d.new_ip){showAlert('✅ '+d.message,'success');setTimeout(function(){window.location.href='http://'+d.new_ip;},5000);}
else{showAlert('❌ 失败：'+d.message,'error');}}catch(e){showAlert('⚠️ 切换中，请等待 10 秒后刷新页面','info');setTimeout(function(){location.reload();},10000);}}
async function logout(){try{await fetch('/api/logout');showAlert('✅ 已登出，正在跳转...','info');setTimeout(function(){window.location.href='/login';},500);}
catch(e){showAlert('❌ 登出失败：'+e,'error');}}
window.onload=function(){loadStatus();};</script></body></html>
)rawliteral";

// ==================== 页面处理函数 ====================

esp_err_t index_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 访问首页");
    
    if (!nvs_is_configured()) {
        ESP_LOGI(TAG, "未配置管理员，重定向到 /setup");
        return send_redirect(req, "/setup");
    }

    if (auth_check_session(req)) {
        ESP_LOGI(TAG, "已登录，重定向到 /admin");
        return send_redirect(req, "/admin");
    } else {
        ESP_LOGI(TAG, "未登录，重定向到 /login");
        return send_redirect(req, "/login");
    }
}

esp_err_t login_page_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 访问登录页面");
    return send_html(req, LOGIN_HTML, strlen(LOGIN_HTML));
}

esp_err_t setup_page_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 访问设置页面");
    
    // 如果已配置管理员，重定向到登录页
    if (nvs_is_configured()) {
        ESP_LOGW(TAG, "管理员已配置，重定向到 /login");
        return send_redirect(req, "/login");
    }

    return send_html(req, SETUP_HTML, strlen(SETUP_HTML));
}

esp_err_t admin_page_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 访问管理后台");
    
    if (!auth_check_session(req)) {
        ESP_LOGW(TAG, "未授权访问，重定向到 /login");
        return send_redirect(req, "/login");
    }

    return send_html(req, ADMIN_HTML, strlen(ADMIN_HTML));
}

// ==================== API 处理函数 ====================

esp_err_t api_login_handler(httpd_req_t *req)
{
    // 打印完整的 HTTP 请求信息
    log_http_request(req);
    
    char buf[512];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        ESP_LOGE(TAG, "[HTTP 请求] 登录请求无效，ret=%d", ret);
        log_json("login_error", "error", "请求无效", "ret", NULL, NULL, NULL);
        return send_response(req, false, "请求无效", NULL, NULL, NULL, NULL, false);
    }
    buf[ret] = '\0';
    
    // JSON 格式日志：请求内容
    log_json("login_request", "method", "POST", "uri", "/api/login", "body", buf);
    ESP_LOGI(TAG, "[HTTP 请求] 登录请求原始数据：%s", buf);

    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        ESP_LOGE(TAG, "[HTTP 请求] JSON 解析失败：%s", buf);
        log_json("login_error", "error", "JSON 解析失败", "body", buf, NULL, NULL);
        return send_response(req, false, "JSON 解析失败", NULL, NULL, NULL, NULL, false);
    }

    cJSON *username_item = cJSON_GetObjectItemCaseSensitive(root, "username");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(root, "password");

    if (!cJSON_IsString(username_item) || !cJSON_IsString(password_item)) {
        ESP_LOGE(TAG, "[HTTP 请求] 参数无效：username 或 password 不是字符串");
        log_json("login_error", "error", "参数无效", NULL, NULL, NULL, NULL);
        cJSON_Delete(root);
        return send_response(req, false, "参数无效", NULL, NULL, NULL, NULL, false);
    }

    const char *username = username_item->valuestring != NULL ? username_item->valuestring : "";
    const char *password_hash = password_item->valuestring != NULL ? password_item->valuestring : "";
    
    // JSON 格式日志：解析参数
    log_json("login_parse", "username", username, "password_hash", password_hash, "hash_len", NULL);
    ESP_LOGI(TAG, "[HTTP 请求] 解析参数：username='%s', password_hash='%s' (长度=%d)",
             username, password_hash, strlen(password_hash));

    // 重要：在 cJSON_Delete 之前调用 auth_verify_credentials，避免悬空指针
    bool auth_ok = auth_verify_credentials(username, password_hash);
    cJSON_Delete(root);

    // JSON 格式日志：验证结果
    log_json("login_verify", "auth_ok", auth_ok ? "true" : "false", "username", username, NULL, NULL);
    ESP_LOGI(TAG, "[HTTP 请求] 验证结果：auth_ok=%d", auth_ok);

    if (auth_ok) {
        ESP_LOGI(TAG, "[HTTP 响应] 登录验证成功");
        // 使用统一响应函数，设置 Cookie
        return send_response(req, true, "登录成功", NULL, NULL, NULL, NULL, true);
    } else {
        ESP_LOGW(TAG, "[HTTP 响应] 登录验证失败");
        return send_response(req, false, "用户名或密码错误", NULL, NULL, NULL, NULL, false);
    }
}

esp_err_t api_logout_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 登出请求");
    log_http_request(req);
    
    esp_err_t err = auth_destroy_session(req);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "登出时清除 Cookie 失败：%s", esp_err_to_name(err));
    }
    
    log_json("logout", "status", "ok", NULL, NULL, NULL, NULL);
    return send_response(req, true, "登出成功", NULL, NULL, NULL, NULL, false);
}

esp_err_t api_setup_admin_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 设置管理员请求");
    log_http_request(req);
    
    char buf[512];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        ESP_LOGE(TAG, "[HTTP 请求] 设置管理员请求无效，ret=%d", ret);
        log_json("setup_error", "error", "请求无效", NULL, NULL, NULL, NULL);
        return send_response(req, false, "请求无效", NULL, NULL, NULL, NULL, false);
    }
    buf[ret] = '\0';
    
    log_json("setup_request", "body", buf, NULL, NULL, NULL, NULL);
    ESP_LOGI(TAG, "[HTTP 请求] 设置管理员请求原始数据：%s", buf);

    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        ESP_LOGE(TAG, "[HTTP 请求] JSON 解析失败：%s", buf);
        log_json("setup_error", "error", "JSON 解析失败", NULL, NULL, NULL, NULL);
        return send_response(req, false, "JSON 解析失败", NULL, NULL, NULL, NULL, false);
    }

    cJSON *username_item = cJSON_GetObjectItemCaseSensitive(root, "username");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(root, "password");

    if (!cJSON_IsString(username_item) || !cJSON_IsString(password_item)) {
        ESP_LOGE(TAG, "[HTTP 请求] 参数无效：username 或 password 不是字符串");
        log_json("setup_error", "error", "参数无效", NULL, NULL, NULL, NULL);
        cJSON_Delete(root);
        return send_response(req, false, "参数无效", NULL, NULL, NULL, NULL, false);
    }

    const char *username = username_item->valuestring != NULL ? username_item->valuestring : "";
    const char *password_hash = password_item->valuestring != NULL ? password_item->valuestring : "";
    
    log_json("setup_parse", "username", username, "password_hash_len", NULL, NULL, NULL);
    ESP_LOGI(TAG, "[HTTP 请求] 解析参数：username='%s', password_hash='%s' (长度=%d)",
             username, password_hash, strlen(password_hash));

    // 重要：在 cJSON_Delete 之前调用 nvs_set_admin_creds，避免悬空指针
    esp_err_t err = nvs_set_admin_creds(username, password_hash);
    cJSON_Delete(root);

    if (err == ESP_OK) {
        nvs_set_configured(true);
        ESP_LOGI(TAG, "[HTTP 响应] 管理员设置成功");
        log_json("setup_success", "status", "ok", "username", username, NULL, NULL);
        return send_response(req, true, "管理员设置成功", NULL, NULL, NULL, NULL, false);
    } else {
        ESP_LOGE(TAG, "[HTTP 响应] NVS 保存失败");
        log_json("setup_error", "error", "NVS 保存失败", NULL, NULL, NULL, NULL);
        return send_response(req, false, "NVS 保存失败", NULL, NULL, NULL, NULL, false);
    }
}

esp_err_t api_is_setup_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 检查管理员配置");
    
    char user[33], hash[PASSWORD_HASH_BUF_LEN];
    bool admin_configured = (nvs_get_admin_creds(user, sizeof(user), hash, sizeof(hash)) == ESP_OK);

    ESP_LOGI(TAG, "[HTTP 响应] 管理员配置状态：%d (user='%s')", admin_configured, admin_configured ? user : "N/A");
    log_json("is_setup", "admin_configured", admin_configured ? "true" : "false", "user", admin_configured ? user : "N/A", NULL, NULL);
    
    // 使用统一响应函数
    return send_response(req, true, "查询成功", "admin_configured", admin_configured ? "true" : "false", NULL, NULL, false);
}

esp_err_t api_status_handler(httpd_req_t *req)
{
    ESP_LOGI(TAG, "[HTTP 请求] 获取设备状态");
    
    if (!auth_check_session(req)) {
        ESP_LOGW(TAG, "未授权访问，返回 401");
        httpd_resp_set_status(req, "401 Unauthorized");
        return httpd_resp_send(req, NULL, 0);
    }

    wifi_mode_t mode = wifi_config_get_mode();
    cJSON *resp = cJSON_CreateObject();

    if (mode == WIFI_MODE_STA || mode == WIFI_MODE_APSTA) {
        char ip_str[32];
        if (wifi_config_get_ip(ip_str, sizeof(ip_str)) == ESP_OK) {
            // 从 NVS 获取 SSID
            char ssid[33], pass[65];
            if (nvs_get_wifi_creds(ssid, sizeof(ssid), pass, sizeof(pass))) {
                cJSON_AddStringToObject(resp, "mode", "STA");
                cJSON_AddStringToObject(resp, "ip", ip_str);
                cJSON_AddStringToObject(resp, "ssid", ssid);

                // 获取实际 RSSI，先检查是否已连接
                wifi_ap_record_t ap_info = {0};
                esp_err_t rssi_err = esp_wifi_sta_get_ap_info(&ap_info);
                if (rssi_err == ESP_OK && ap_info.rssi != 0) {
                    // 已连接且有信号
                    cJSON_AddNumberToObject(resp, "rssi", ap_info.rssi);
                } else {
                    // 未连接或信号异常
                    cJSON_AddNumberToObject(resp, "rssi", 0);
                }
            } else {
                cJSON_AddStringToObject(resp, "mode", "STA");
                cJSON_AddStringToObject(resp, "ip", ip_str);
                cJSON_AddStringToObject(resp, "ssid", "unknown");
                cJSON_AddNumberToObject(resp, "rssi", 0);
            }
        } else {
            cJSON_AddStringToObject(resp, "mode", "STA");
            cJSON_AddStringToObject(resp, "ip", "-");
            cJSON_AddStringToObject(resp, "ssid", "-");
            cJSON_AddNumberToObject(resp, "rssi", 0);
        }
    } else {
        cJSON_AddStringToObject(resp, "mode", "AP");
        cJSON_AddStringToObject(resp, "ip", "192.168.4.1");
        cJSON_AddStringToObject(resp, "ssid", "ESP32-MouseTool");
        cJSON_AddNumberToObject(resp, "rssi", 0);
    }

    char *resp_str = cJSON_PrintUnformatted(resp);
    log_json("status", "mode", mode == WIFI_MODE_STA ? "STA" : "AP", "ip", 
             mode == WIFI_MODE_STA ? cJSON_GetObjectItem(resp, "ip")->valuestring : "192.168.4.1", NULL, NULL);
    ESP_LOGI(TAG, "[HTTP 响应] 状态：%s", resp_str);
    
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    free(resp_str);
    cJSON_Delete(resp);

    return ESP_OK;
}

esp_err_t api_scan_wifi_handler(httpd_req_t *req)
{
    if (!auth_check_session(req)) {
        httpd_resp_set_status(req, "401 Unauthorized");
        return httpd_resp_send(req, NULL, 0);
    }
    
    cJSON *resp = cJSON_CreateObject();
    wifi_mode_t mode = wifi_config_get_mode();
    
    if (mode == WIFI_MODE_AP) {
        // AP 模式：返回启动时扫描的缓存
        cJSON_AddBoolToObject(resp, "success", true);
        cJSON *aps_array = cJSON_CreateArray();

        // 使用缓存数据，检查数量
        ESP_LOGI(TAG, "AP 模式，缓存 WiFi 数量：%d", g_scan_count);
        for (int i = 0; i < g_scan_count && i < 20; i++) {
            cJSON *ap_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(ap_obj, "ssid", (char*)g_scan_cache[i].ssid);
            cJSON_AddNumberToObject(ap_obj, "rssi", g_scan_cache[i].rssi);
            cJSON_AddItemToArray(aps_array, ap_obj);
        }

        cJSON_AddItemToObject(resp, "aps", aps_array);

        // 添加提示信息
        if (g_scan_count == 0) {
            cJSON_AddStringToObject(resp, "note", "启动时未扫描到 WiFi，请重启设备重新扫描");
        }

        ESP_LOGI(TAG, "返回 AP 模式 WiFi 列表，共 %d 个", g_scan_count);
    } else {
        // STA 模式：执行实时扫描
        wifi_ap_record_t ap_records[20];
        uint16_t number = 20;

        esp_err_t err = wifi_config_scan(ap_records, &number);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "扫描失败：%s", esp_err_to_name(err));
            cJSON_AddBoolToObject(resp, "success", false);
            cJSON_AddStringToObject(resp, "error", "扫描失败");
            char *resp_str = cJSON_PrintUnformatted(resp);
            httpd_resp_set_type(req, "application/json");
            httpd_resp_send(req, resp_str, strlen(resp_str));
            free(resp_str);
            cJSON_Delete(resp);
            return ESP_OK;
        }

        cJSON_AddBoolToObject(resp, "success", true);
        cJSON *aps_array = cJSON_CreateArray();
        for (int i = 0; i < number; i++) {
            cJSON *ap_obj = cJSON_CreateObject();
            cJSON_AddStringToObject(ap_obj, "ssid", (char*)ap_records[i].ssid);
            cJSON_AddNumberToObject(ap_obj, "rssi", ap_records[i].rssi);
            cJSON_AddItemToArray(aps_array, ap_obj);
        }
        cJSON_AddItemToObject(resp, "aps", aps_array);
        ESP_LOGI(TAG, "扫描完成，找到 %d 个 WiFi", number);
    }

    char *resp_str = cJSON_PrintUnformatted(resp);
    ESP_LOGI(TAG, "扫描响应：%s", resp_str);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    free(resp_str);
    cJSON_Delete(resp);

    return ESP_OK;
}

esp_err_t api_connect_wifi_handler(httpd_req_t *req)
{
    if (!auth_check_session(req)) {
        httpd_resp_set_status(req, "401 Unauthorized");
        return httpd_resp_send(req, NULL, 0);
    }
    
    char buf[512];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "请求无效");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }
    buf[ret] = '\0';

    // 打印原始请求内容
    ESP_LOGI(TAG, "[connect_wifi] 原始请求：%s", buf);

    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        ESP_LOGE(TAG, "[connect_wifi] JSON 解析失败：%s", buf);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "JSON 解析失败");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }

    cJSON *ssid_item = cJSON_GetObjectItemCaseSensitive(root, "ssid");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(root, "password");

    if (!cJSON_IsString(ssid_item) || !cJSON_IsString(password_item)) {
        ESP_LOGE(TAG, "[connect_wifi] 参数类型错误");
        cJSON_Delete(root);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "参数无效");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }

    const char *ssid = ssid_item->valuestring != NULL ? ssid_item->valuestring : "";
    const char *password = password_item->valuestring != NULL ? password_item->valuestring : "";

    // 打印解析后的请求内容
    ESP_LOGI(TAG, "[connect_wifi] 解析结果：ssid='%s' (长度=%d), password 长度=%d",
             ssid, strlen(ssid), strlen(password));

    // ⭐ 在 cJSON_Delete 之前调用 nvs_set_wifi_creds，避免使用已释放的指针
    esp_err_t err = nvs_set_wifi_creds(ssid, password);
    cJSON_Delete(root);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "[connect_wifi] NVS 保存失败");
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "NVS 保存失败");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }

    // 构建并打印响应内容
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "success", true);
    cJSON_AddStringToObject(resp, "message", "设备将在 3 秒后重启");
    cJSON_AddStringToObject(resp, "action", "restart");
    char *resp_str = cJSON_PrintUnformatted(resp);
    ESP_LOGI(TAG, "[connect_wifi] 响应内容：%s", resp_str);
    
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    free(resp_str);
    cJSON_Delete(resp);

    vTaskDelay(pdMS_TO_TICKS(3000));
    ESP_LOGI(TAG, "设备重启中...");
    esp_restart();

    return ESP_OK;
}

esp_err_t api_try_connect_handler(httpd_req_t *req)
{
    if (!auth_check_session(req)) {
        httpd_resp_set_status(req, "401 Unauthorized");
        return httpd_resp_send(req, NULL, 0);
    }
    
    char buf[512];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "请求无效");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }
    buf[ret] = '\0';
    
    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "JSON 解析失败");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }
    
    cJSON *ssid_item = cJSON_GetObjectItemCaseSensitive(root, "ssid");
    cJSON *password_item = cJSON_GetObjectItemCaseSensitive(root, "password");
    
    if (!cJSON_IsString(ssid_item) || !cJSON_IsString(password_item)) {
        cJSON_Delete(root);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "参数无效");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }
    
    const char *ssid = ssid_item->valuestring != NULL ? ssid_item->valuestring : "";
    const char *password = password_item->valuestring != NULL ? password_item->valuestring : "";
    
    // 打印日志（在 cJSON_Delete 之前）
    ESP_LOGI(TAG, "收到切换请求：SSID=%s, 密码长度=%d", ssid, strlen(password));
    
    cJSON_Delete(root);
    
    // 保存当前配置（用于失败时恢复）
    wifi_config_t old_config = {0};  // 初始化为 0
    esp_err_t get_config_err = esp_wifi_get_config(WIFI_IF_STA, &old_config);
    if (get_config_err != ESP_OK) {
        ESP_LOGW(TAG, "获取旧 WiFi 配置失败：%s", esp_err_to_name(get_config_err));
    }
    
    // 配置新 WiFi
    wifi_config_t new_config = {0};
    strncpy((char*)new_config.sta.ssid, ssid, 32);
    strncpy((char*)new_config.sta.password, password, 64);
    
    // 【第一步】尝试连接新 WiFi
    ESP_LOGI(TAG, "尝试连接新 WiFi...");
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(500));
    
    esp_wifi_set_config(WIFI_IF_STA, &new_config);
    esp_wifi_connect();
    
    // 等待连接（10 秒超时）
    if (!wifi_config_wait_connected(10000)) {
        ESP_LOGW(TAG, "新 WiFi 连接失败，恢复旧配置");
        esp_wifi_disconnect();
        vTaskDelay(pdMS_TO_TICKS(500));
        // 尝试恢复旧配置
        if (get_config_err == ESP_OK && strlen((char*)old_config.sta.ssid) > 0) {
            esp_wifi_set_config(WIFI_IF_STA, &old_config);
        } else {
            // 旧配置无效，保持断开
            ESP_LOGW(TAG, "旧 WiFi 配置无效");
        }
        esp_wifi_connect();
        
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "success", false);
        cJSON_AddStringToObject(resp, "message", "连接失败");
        char *resp_str = cJSON_PrintUnformatted(resp);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp_str, strlen(resp_str));
        free(resp_str);
        cJSON_Delete(resp);
        return ESP_OK;
    }
    
    // 【第二步】连接成功，获取新 IP
    char new_ip_str[32];
    if (wifi_config_get_ip(new_ip_str, sizeof(new_ip_str)) != ESP_OK) {
        snprintf(new_ip_str, sizeof(new_ip_str), "unknown");
    }
    ESP_LOGI(TAG, "新 WiFi 连接成功，IP: %s", new_ip_str);
    
    // 【第三步】检查是否需要切回旧 WiFi（确保能发送 HTTP 响应）
    if (get_config_err == ESP_OK && strlen((char*)old_config.sta.ssid) > 0) {
        ESP_LOGI(TAG, "切回旧 WiFi 以发送响应：%s", (char*)old_config.sta.ssid);
        esp_wifi_disconnect();
        vTaskDelay(pdMS_TO_TICKS(500));
        
        esp_wifi_set_config(WIFI_IF_STA, &old_config);
        esp_wifi_connect();
        
        // 等待旧 WiFi 重连（5 秒超时）
        if (!wifi_config_wait_connected(5000)) {
            ESP_LOGW(TAG, "旧 WiFi 重连失败，尝试恢复新 WiFi");
            esp_wifi_disconnect();
            vTaskDelay(pdMS_TO_TICKS(500));
            esp_wifi_set_config(WIFI_IF_STA, &new_config);
            esp_wifi_connect();
            
            cJSON *resp = cJSON_CreateObject();
            cJSON_AddBoolToObject(resp, "success", false);
            cJSON_AddStringToObject(resp, "message", "重连失败");
            char *resp_str = cJSON_PrintUnformatted(resp);
            httpd_resp_set_type(req, "application/json");
            httpd_resp_send(req, resp_str, strlen(resp_str));
            free(resp_str);
            cJSON_Delete(resp);
            return ESP_OK;
        }
        
        ESP_LOGI(TAG, "已切回旧 WiFi，准备发送响应");
    } else {
        ESP_LOGI(TAG, "旧 WiFi 配置为空，保持新连接");
    }

    // 【第四步】暂时不保存，等待切换成功后再保存
    // nvs_set_wifi_creds(ssid, password);  // ❌ 删除这行，移到第七步

    // 【第五步】发送响应（包含新 IP）
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "success", true);
    cJSON_AddStringToObject(resp, "action", "switch");
    cJSON_AddStringToObject(resp, "new_ip", new_ip_str);
    cJSON_AddStringToObject(resp, "new_ssid", ssid);
    cJSON_AddStringToObject(resp, "message", "切换成功，5 秒后将跳转到新 IP");
    
    char *resp_str = cJSON_PrintUnformatted(resp);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp_str, strlen(resp_str));
    free(resp_str);
    cJSON_Delete(resp);
    
    ESP_LOGI(TAG, "响应已发送，等待前端跳转...");
    
    // 【第六步】等待 6 秒（让前端收到响应并跳转，略长于前端 5 秒跳转时间）
    vTaskDelay(pdMS_TO_TICKS(6000));
    
    // 【第七步】正式切换到新 WiFi
    ESP_LOGI(TAG, "正式切换到新 WiFi...");
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(500));

    esp_wifi_set_config(WIFI_IF_STA, &new_config);
    esp_wifi_connect();

    // 等待连接成功后保存 NVS
    if (wifi_config_wait_connected(10000)) {
        ESP_LOGI(TAG, "切换成功，保存配置到 NVS");
        nvs_set_wifi_creds(ssid, password);  // ✅ 切换成功后保存
    } else {
        ESP_LOGW(TAG, "切换失败，不保存配置");
    }

    ESP_LOGI(TAG, "切换完成");

    return ESP_OK;
}
