# JSON Converters 单元测试

## 📖 测试文件说明

| 文件 | 说明 |
|------|------|
| `json_converters.c` | 被测试的源代码 |
| `json_converters.h` | 头文件 |
| `test_json_converters.c` | Unity 单元测试代码 |

## 🚀 运行测试

### 方法 1：运行所有测试

```bash
cd D:\code\project\esp32\eps-idf\Bluetooth_Bridge\tool\usb_mouse_info_tool
idf.py build
idf.py test
```

### 方法 2：运行特定测试

```bash
# 运行所有 json_converters 测试
idf.py test --filter json_converters

# 运行特定测试用例
idf.py test --filter "httpd_req_to_json_simple"
```

### 方法 3：在设备上运行

```bash
# 烧录并运行测试
idf.py -p COM6 flash monitor
```

## 📋 测试用例列表

### 基础功能测试

| 测试用例 | 说明 | 标签 |
|----------|------|------|
| `httpd_req_to_json_simple - POST 请求` | 测试 POST 请求转换 | `[json_converters]` |
| `httpd_req_to_json_simple - GET 请求` | 测试 GET 请求转换 | `[json_converters]` |
| `httpd_req_to_json_simple - PUT 请求` | 测试 PUT 请求转换 | `[json_converters]` |
| `httpd_req_to_json_simple - DELETE 请求` | 测试 DELETE 请求转换 | `[json_converters]` |
| `httpd_req_to_json_simple - 未知方法` | 测试未知 HTTP 方法 | `[json_converters]` |

### 边界条件测试

| 测试用例 | 说明 | 标签 |
|----------|------|------|
| `httpd_req_to_json_simple - NULL 输入` | 测试 NULL 指针处理 | `[json_converters]` |
| `httpd_req_to_json_simple - URI 为 NULL` | 测试 URI 为 NULL 的情况 | `[json_converters]` |
| `httpd_req_to_json - NULL 输入` | 测试完整版 NULL 输入 | `[json_converters]` |

### 集成测试

| 测试用例 | 说明 | 标签 |
|----------|------|------|
| `httpd_req_to_json - 完整请求` | 测试真实 HTTP 请求（需要服务器环境） | `[integration]` |

### 其他测试

| 测试用例 | 说明 | 标签 |
|----------|------|------|
| `log_http_request_json - NULL 输入不崩溃` | 测试日志函数健壮性 | `[json_converters]` |
| `方法 ID 映射 - 所有标准方法` | 测试所有 HTTP 方法映射 | `[json_converters]` |
| `JSON 输出格式 - 有效的 JSON` | 测试生成的 JSON 格式正确性 | `[json_converters]` |
| `内存管理 - 多次调用无泄漏` | 测试内存泄漏 | `[json_converters]` |

## 📊 预期输出

```
=================================
JSON Converters 单元测试
=================================

[==========] Running 12 tests
[----------] Running json_converters tests

[ RUN      ] httpd_req_to_json_simple - POST 请求
✅ JSON 输出：{"method":"POST","uri":"/api/login","content_len":99}
[       OK ] httpd_req_to_json_simple - POST 请求

[ RUN      ] httpd_req_to_json_simple - GET 请求
✅ JSON 输出：{"method":"GET","uri":"/api/status","content_len":0}
[       OK ] httpd_req_to_json_simple - GET 请求

...

[==========] 12 tests ran
[  PASSED  ] 11 tests
[  SKIPPED ] 1 tests (集成测试)
```

## 🔧 配置说明

### 启用 Unity 测试

在 `sdkconfig` 中确保以下配置已启用：

```
CONFIG_UNITY_ENABLE=y
CONFIG_UNITY_ENABLE_FLOAT=y
CONFIG_UNITY_ENABLE_DOUBLE=y
```

### 使用 menuconfig 配置

```bash
idf.py menuconfig
```

导航到：
```
Component config → Unity → Enable Unity
```

## 🐛 故障排查

### 问题 1：测试编译失败

**错误**：`undefined reference to 'httpd_req_to_json'`

**解决**：确保 `json_converters.c` 已添加到 `CMakeLists.txt`

### 问题 2：测试无法运行

**错误**：`No tests found`

**解决**：
1. 检查 `CONFIG_UNITY_ENABLE=y`
2. 重新运行 `idf.py fullclean`
3. 重新编译 `idf.py build`

### 问题 3：内存泄漏警告

如果看到内存泄漏警告，检查：
1. 所有 `malloc`/`cJSON_Create*` 都有对应的 `free`/`cJSON_Delete`
2. 测试函数中的 `free(json)` 是否执行

## 📝 添加新测试

### 测试模板

```c
TEST_CASE("测试名称", "[标签]")
{
    // 1. 准备测试数据
    httpd_req_t req = create_mock_request(2, "/api/test", 0);
    
    // 2. 调用被测试函数
    char *json = httpd_req_to_json_simple(&req);
    
    // 3. 断言结果
    TEST_ASSERT_NOT_NULL(json);
    TEST_ASSERT_NOT_NULL(strstr(json, "\"method\":\"POST\""));
    
    // 4. 清理资源
    free(json);
}
```

### 常用断言宏

| 宏 | 说明 |
|------|------|
| `TEST_ASSERT(condition)` | 断言条件为真 |
| `TEST_ASSERT_NOT_NULL(ptr)` | 断言指针不为 NULL |
| `TEST_ASSERT_NULL(ptr)` | 断言指针为 NULL |
| `TEST_ASSERT_TRUE(bool)` | 断言布尔值为真 |
| `TEST_ASSERT_FALSE(bool)` | 断言布尔值为假 |
| `TEST_ASSERT_EQUAL_INT(expected, actual)` | 断言整数相等 |
| `TEST_ASSERT_EQUAL_STRING(expected, actual)` | 断言字符串相等 |
| `TEST_ASSERT_NOT_NULL(strstr(str, substr))` | 断言字符串包含子串 |

## 📚 参考资源

- [Unity 测试框架文档](https://github.com/ThrowTheSwitch/Unity)
- [ESP-IDF 测试指南](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/unit-tests.html)
- [cJSON 文档](https://github.com/DaveGamble/cJSON)

---

**最后更新**: 2026-03-28
**作者**: USB Mouse Info Tool Team
