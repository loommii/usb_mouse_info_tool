# ESP32 USB 鼠标信息工具

支持 WiFi 配网的 ESP32-S3 USB 鼠标调试工具

## 版本信息

- **当前版本**: 1.0.0
- **ESP-IDF**: v6.0
- **目标芯片**: ESP32-S3

## 功能特性

- 🔌 USB 鼠标信息采集
- 📡 WiFi 配网（AP 模式）
- 🌐 Web 管理界面
- 💾 NVS 配置存储
- 🔄 自动重连

## 硬件要求

- ESP32-S3 开发板（需支持 USB OTG）
- USB 鼠标

## 快速开始

### 1. 环境准备

```bash
git clone https://github.com/loommii/usb_mouse_info_tool.git
cd usb_mouse_info_tool
```

### 2. 编译烧录

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

### 3. 配网使用

1. 手机连接 WiFi: `ESP32-MouseTool`
2. 浏览器访问：`192.168.4.1`
3. 设置管理员账号
4. 选择 WiFi 并输入密码
5. 等待连接成功

## 项目结构

```
usb_mouse_info_tool/
├── main/
│   └── usb_mouse_info_tool.c    # 主程序
├── CMakeLists.txt               # 构建配置
├── version.txt                  # 版本信息
├── README.md                    # 说明文档
└── .gitignore                   # Git 忽略文件
```

## 版本历史

### v1.0.0 (2026-03-27)

- ✅ 初始版本
- ✅ USB 鼠标信息采集
- ✅ WiFi 配网功能
- ✅ Web 管理界面
- ✅ 启动时自动扫描 WiFi
- ✅ NVS 配置存储

## 许可证

GPL-3.0 - 本软件是自由软件，你可以自由地使用、修改和分发，但修改后的版本必须同样使用 GPL-3.0 许可证开源。

详见 [LICENSE](LICENSE) 文件。

## 贡献者

- loommii

## 相关链接

- [GitHub 仓库](https://github.com/loommii/usb_mouse_info_tool)
- [ESP-IDF 文档](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/)
