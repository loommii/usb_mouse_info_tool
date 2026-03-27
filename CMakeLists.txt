# USB Mouse Info Tool - WiFi Config Version
# 支持 AP+STA 配网模式

cmake_minimum_required(VERSION 3.22)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 设置最小化构建
idf_build_set_property(MINIMAL_BUILD ON)

# 设置项目版本号
set(PROJECT_VER "1.0.0")
set(PROJECT_VER_NUMBER 10000)

project(usb_mouse_info_tool)
