# ESP32 USB 鼠标配网工具

<div align="center">

![Version](https://img.shields.io/badge/version-1.1.0-blue.svg)
![ESP32](https://img.shields.io/badge/chip-ESP32--S3-green.svg)
![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v6.0-orange.svg)
![License](https://img.shields.io/badge/license-GPL--3.0-lightgrey.svg)

**基于 ESP32-S3 的 USB 鼠标配网工具**  
支持 AP/STA 模式、WiFi 扫描、NVS 配置存储和 Web 管理界面

</div>

---

## ✨ 功能特性

### 核心功能

- 🔐 **登录验证系统** - SHA-256 密码哈希，安全存储
- 👤 **管理员设置** - 首次使用时设置管理员账号
- 📡 **AP 模式配网** - 设备启动时扫描 WiFi，通过 Web 界面配置
- 🔄 **STA 模式管理** - 双 WiFi 切换，无需重启
- 🔘 **硬件重置按钮** - 长按 5 秒擦除 NVS，恢复出厂设置
- 💡 **WS2812 LED 指示** - 重置时红色闪烁提示

### 技术特性

- 🛡️ **密码安全** - 前端 SHA-256 哈希，后端存储哈希值
- 🍪 **Cookie 认证** - 24 小时会话有效期
- 📱 **响应式设计** - 手机/电脑通用 Web 界面
- 🔧 **模块化架构** - 8 个独立模块，易于维护
- 📊 **详细日志** - 串口输出完整调试信息
- 🌐 **全中文界面** - 所有错误信息均为中文
- 📶 **启动扫描缓存** - 支持隐藏 WiFi 连接
- 🌐 **自动 DHCP** - 自动获取 IP 地址

---

## 🔧 硬件要求

### 开发板

- **芯片**: ESP32-S3
- **Flash**: ≥ 4MB（推荐 16MB）
- **PSRAM**: ≥ 2MB（推荐 8MB）
- **USB**: 支持 USB OTG（用于 USB 鼠标）

### 推荐型号

- **ESP32-S3-N16R8** - 16MB Flash + 8MB PSRAM
- **ESP32-S3-DevKitC-1** - 官方开发板

### GPIO 分配

| GPIO | 功能 | 说明 |
|------|------|------|
| GPIO 0 | BOOT 键 | 重置按钮（长按 5 秒擦除 NVS） |
| GPIO 48 | WS2812 LED | 状态指示灯 |
| GPIO 19 | USB D- | USB Host 数据 - |
| GPIO 20 | USB D+ | USB Host 数据 + |

---

## 💻 软件环境

### 必需软件

- **ESP-IDF**: v6.0 或更高版本
- **CMake**: 3.16 或更高版本
- **Python**: 3.8 或更高版本
- **Git**: 2.0 或更高版本

### 组件依赖

```yaml
dependencies:
  idf: '>=5.0'
  espressif/usb: ^1.3.0
  espressif/usb_host_hid: ^1.1.0
  espressif/led_strip: ^3.0.3
  espressif/cjson: ^1.7.19~1
```

---

## 🚀 快速开始

### 1. 克隆项目

```bash
cd D:\code\project\esp32\eps-idf\Bluetooth_Bridge\tool
git clone <repository-url> usb_mouse_info_tool
cd usb_mouse_info_tool
```

### 2. 设置环境变量

```bash
# Windows PowerShell
. $env:IDF_PATH\export.ps1

# Linux/macOS
. $IDF_PATH/export.sh
```

### 3. 配置项目

```bash
idf.py menuconfig
```

推荐配置：
- **Serial flasher config** → 选择正确的 COM 端口
- **Component config** → ESP HTTP Server → 增加最大 URI 处理器数量

### 4. 编译项目

```bash
idf.py build
```

### 5. 烧录固件

```bash
# Windows
idf.py -p COM6 flash monitor

# Linux
idf.py -p /dev/ttyUSB0 flash monitor

# 查看输出
# 启动后显示：
# I (xxx) APP_MAIN: ESP32 配网工具 v1.1.0
# I (xxx) APP_MAIN: 手机连接 WiFi: ESP32-MouseTool
# I (xxx) APP_MAIN: 浏览器访问：http://192.168.4.1
```

---

## 📖 使用指南

### 首次使用

1. **连接设备**
   - 烧录固件后，设备自动启动
   - 手机/电脑连接 WiFi：`ESP32-MouseTool`

2. **访问管理后台**
   - 浏览器打开：`http://192.168.4.1`
   - 自动跳转到管理员设置页面

3. **设置管理员**
   - 用户名：≥ 3 字符
   - 密码：≥ 6 字符
   - 确认密码：必须一致
   - 点击"保存配置"

4. **登录**
   - 输入用户名和密码
   - 点击"登录"
   - 成功登录后进入管理后台

### AP 模式配网

1. **选择 WiFi**
   - 管理后台显示启动时扫描的 WiFi 列表
   - 点击要连接的 WiFi

2. **输入密码**
   - 输入 WiFi 密码
   - 点击"保存并重启"

3. **等待重启**
   - 设备保存配置后自动重启
   - 约 5 秒后刷新页面

4. **查看新 IP**
   - 设备连接到新 WiFi
   - 从路由器获取新 IP
   - 使用新 IP 访问管理后台

### STA 模式切换 WiFi

1. **扫描 WiFi**
   - 点击"🔍 扫描 WiFi"按钮
   - 等待扫描完成（约 2 秒）

2. **选择新 WiFi**
   - 从列表中选择新 WiFi
   - 输入密码
   - 点击"📡 尝试连接"

3. **自动跳转**
   - 设备先连接新 WiFi 获取 IP
   - 切回旧 WiFi 返回响应
   - 前端自动跳转到新 IP

### 硬件重置

**警告：此操作将擦除所有配置！**

1. **长按 BOOT 键**
   - 按住开发板上的 BOOT 键

2. **观察 LED**
   - 1 秒后：LED 开始红色闪烁
   - 继续长按 4 秒（共 5 秒）

3. **等待重启**
   - LED 停止闪烁
   - 设备自动重启
   - 回到首次使用状态

---

## 📡 API 文档

### 认证 API

#### POST /api/login

登录验证

**请求体：**
```json
{
  "username": "admin",
  "password": "<SHA-256 hash>"
}
```

**响应：**
```json
{
  "success": true,
  "message": "登录成功"
}
```

#### GET /api/logout

登出

**响应：**
```json
{
  "success": true
}
```

#### POST /api/setup_admin

设置管理员

**请求体：**
```json
{
  "username": "admin",
  "password": "<SHA-256 hash>"
}
```

**响应：**
```json
{
  "success": true
}
```

#### GET /api/is_setup

检查管理员是否已设置

**响应：**
```json
{
  "admin_configured": true
}
```

### 状态 API

#### GET /api/status

获取设备状态

**响应：**
```json
{
  "mode": "STA",
  "ip": "192.168.1.100",
  "ssid": "MyWiFi",
  "rssi": -60
}
```

#### GET /api/scan_wifi

扫描 WiFi

**响应：**
```json
{
  "success": true,
  "aps": [
    {
      "ssid": "WiFi1",
      "rssi": -60
    },
    {
      "ssid": "WiFi2",
      "rssi": -75
    }
  ]
}
```

### 配置 API

#### POST /api/connect_wifi

AP 模式保存 WiFi 配置并重启

**请求体：**
```json
{
  "ssid": "MyWiFi",
  "password": "pass123"
}
```

**响应：**
```json
{
  "success": true,
  "message": "设备将在 3 秒后重启",
  "action": "restart"
}
```

#### POST /api/try_connect

STA 模式尝试连接新 WiFi

**请求体：**
```json
{
  "ssid": "NewWiFi",
  "password": "newpass"
}
```

**响应：**
```json
{
  "success": true,
  "action": "switch",
  "new_ip": "192.168.1.105",
  "new_ssid": "NewWiFi"
}
```

---

## 📁 项目结构

```
tool/usb_mouse_info_tool/
├── main/
│   ├── CMakeLists.txt              # 组件构建配置
│   ├── idf_component.yml           # 组件依赖
│   ├── app_main.c                  # 应用程序入口
│   ├── include/
│   │   ├── nvs_storage.h           # NVS 存储管理
│   │   ├── auth_manager.h          # 认证管理
│   │   ├── http_server.h           # HTTP 服务器
│   │   ├── http_handlers.h         # HTTP 请求处理
│   │   ├── wifi_config.h           # WiFi 配置管理
│   │   ├── ws2812_led.h            # WS2812 LED 驱动
│   │   └── reset_button.h          # 重置按钮
│   ├── utils/
│   │   ├── json_converters.h       # JSON 转换器
│   │   └── json_converters.c       # JSON 转换器实现
│   ├── nvs_storage.c               # NVS 存储实现
│   ├── auth_manager.c              # 认证管理实现
│   ├── http_server.c               # HTTP 服务器实现
│   ├── http_handlers.c             # HTTP 处理实现
│   ├── wifi_config.c               # WiFi 配置实现
│   ├── ws2812_led.c                # WS2812 LED 实现
│   └── reset_button.c              # 重置按钮实现
├── LOGIC_FLOWCHART.md              # 完整逻辑思维导图
├── README.md                       # 项目说明文档
├── CMakeLists.txt                  # 项目构建配置
├── sdkconfig.defaults              # SDK 默认配置
├── version.txt                     # 版本信息
└── LICENSE                         # GPL-3.0 许可证
```

### 模块说明

| 模块 | 文件 | 职责 |
|------|------|------|
| **NVS 存储** | `nvs_storage.c/h` | NVS 初始化、读写操作 |
| **认证管理** | `auth_manager.c/h` | 用户认证、会话管理 |
| **HTTP 服务器** | `http_server.c/h` | 服务器启动、路由注册 |
| **HTTP 处理** | `http_handlers.c/h` | API 处理函数、HTML 页面 |
| **WiFi 配置** | `wifi_config.c/h` | WiFi 初始化、连接管理 |
| **WS2812 LED** | `ws2812_led.c/h` | LED 驱动、闪烁效果 |
| **重置按钮** | `reset_button.c/h` | 按键检测、NVS 擦除 |
| **JSON 转换器** | `json_converters.c/h` | HTTP 请求转 JSON 日志 |

---

## 🔍 故障排查

### 无法访问 Web 界面

**问题：** 连接 WiFi 后无法访问 `http://192.168.4.1`

**解决：**
1. 检查 WiFi 是否正确连接
2. 查看串口日志确认 AP 已启动
3. 尝试清除浏览器缓存
4. 重启设备

### 登录失败

**问题：** 输入正确密码但登录失败

**解决：**
1. 检查用户名是否正确（区分大小写）
2. 确认管理员已设置（访问 `/api/is_setup` 检查）
3. 清除浏览器 Cookie 重试
4. 长按 BOOT 键 5 秒重置设备

### WiFi 连接失败

**问题：** 保存 WiFi 配置后无法连接

**解决：**
1. 检查 WiFi 密码是否正确
2. 确认 WiFi 信号强度（RSSI > -80）
3. 查看串口日志获取详细错误
4. 尝试重启设备

### 重置按钮无效

**问题：** 长按 BOOT 键无反应

**解决：**
1. 确认长按时间 ≥ 5 秒
2. 观察 LED 是否闪烁
3. 查看串口日志确认按键检测
4. 检查 GPIO 0 是否正确配置

### 编译错误

**问题：** `idf.py build` 失败

**解决：**
```bash
# 清理构建缓存
idf.py fullclean

# 重新编译
idf.py build

# 如果仍有问题，检查：
# 1. ESP-IDF 版本是否为 v6.0
# 2. 组件依赖是否已安装
# 3. CMake 版本是否 ≥ 3.16
```

---

## 🔒 安全说明

### 密码安全

- **前端哈希**: 密码在浏览器中使用 SHA-256 哈希
- **后端存储**: NVS 中存储哈希值，非明文
- **传输安全**: 哈希值传输，防止中间人攻击

### 会话管理

- **Cookie 有效期**: 24 小时
- **自动过期**: Cookie 过期后需重新登录
- **登出清除**: 主动登出时清除 Cookie

### 物理安全

- **重置按钮**: 长按 5 秒擦除所有配置
- **LED 指示**: 重置时红色闪烁提示
- **防误触**: 需要持续长按才执行

### 建议

1. **修改默认密码**: 首次使用设置强密码
2. **定期更新**: 定期更换管理员密码
3. **物理保护**: 限制对设备的物理访问
4. **网络隔离**: 在独立网络中使用

---

## 🤝 贡献指南

### 提交代码

1. Fork 项目
2. 创建功能分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 开启 Pull Request

### 报告问题

1. 查看现有 Issues
2. 创建新 Issue，描述详细问题
3. 提供复现步骤和日志输出
4. 标注问题类型（Bug/Feature Request）

### 代码规范

- 遵循 ESP-IDF 编码规范
- 添加必要的注释
- 确保编译无警告
- 添加单元测试（如适用）

---

## 📄 许可证

本项目采用 **GPL-3.0-or-later** 许可证。

详见 [LICENSE](LICENSE) 文件。

---

## 📞 联系方式

- **项目地址**: `D:\code\project\esp32\eps-idf\Bluetooth_Bridge\tool\usb_mouse_info_tool`
- **ESP32-S3 规格**: 16MB Flash + 8MB PSRAM
- **ESP-IDF 版本**: v6.0

---

<div align="center">

**Made with ❤️ by USB Mouse Info Tool Team**

[⬆ 返回顶部](#esp32-usb-鼠标配网工具)

</div>
