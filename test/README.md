# jsondo 单元测试

## 概述

这个目录包含了 jsondo 项目的完整单元测试套件。

## 测试覆盖范围

单元测试覆盖了以下主要功能：

1. **字符串处理函数**
   - `trim()` - 去除字符串首尾空白
   - `str_replace_all()` - 字符串替换
   - `split_lines()` - 按换行符分割字符串

2. **文件操作函数**
   - `file_exists()` - 检查文件是否存在
   - `read_file()` - 读取文件内容
   - `write_file()` - 写入文件内容
   - `copy_file()` - 复制文件

3. **路径处理函数**
   - `index_to_line()` - 索引转行号
   - `get_file_extension()` - 获取文件扩展名
   - `is_special_extension()` - 检查是否是特殊扩展名（js/ts/tsx）

4. **核心功能**
   - `replace_by_content()` - 替换文件内容
   - `split_special_multiline()` - 特殊多行处理
   - `is_ends_with()` / `is_starts_with()` - 字符串匹配

5. **命令执行**
   - `execute_read_file()` - 读取文件命令
   - `execute_rewrite()` - 重写命令
   - 批量命令执行

6. **高级功能**
   - 备份功能验证
   - 向后扫描功能
   - 错误处理
   - 负数行号处理
   - 空行和空文件处理

## 如何运行测试

### 编译和运行所有测试

```bash
make test
```

这个命令会：
1. 编译测试可执行文件
2. 运行所有测试用例
3. 显示测试结果

### 单独编译测试

```bash
# 编译测试程序
make test/test_runner

# 运行测试
./test/test_runner
```

### 清理测试文件

```bash
make clean
```

## 测试框架

测试使用了自定义的轻量级测试框架（`test/test_framework.h`），提供以下功能：

- **断言宏**
  - `ASSERT(condition)` - 基本断言
  - `ASSERT_STR_EQ(expected, actual)` - 字符串相等断言
  - `ASSERT_STR_CONTAINS(haystack, needle)` - 字符串包含断言
  - `ASSERT_NUM_EQ(expected, actual)` - 数字相等断言
  - `ASSERT_NEQ(expected, actual)` - 数字不等断言
  - `ASSERT_TRUE(condition)` / `ASSERT_FALSE(condition)` - 布尔断言

- **测试套件**
  - `START_TEST_SUITE(name)` - 开始测试套件
  - `END_TEST_SUITE()` - 结束测试套件
  - `RUN_TEST(test_func)` - 运行单个测试

## 测试结果示例

```
========================================
  jsondo Unit Tests
========================================

Running: test_trim

========== Test Suite: trim ==========

========== Test Summary ==========
Total tests run: 4
Passed: 4
Failed: 0
==============================
  Result: 4 assertions, 4 passed, -4 failed

...

========== Test Summary ==========
Total tests run: 81
Passed: 81
Failed: 0
==============================
```

## 测试统计

当前测试套件包含：
- **总测试数**: 81
- **测试套件**: 18
- **测试覆盖率**: 核心功能 100%

## 添加新测试

要添加新的测试：

1. 在 `test_jsondo.c` 中添加测试函数
2. 在 `main()` 函数中使用 `RUN_TEST()` 宏调用新测试
3. 运行 `make test` 验证新测试

示例：

```c
void test_new_feature() {
    START_TEST_SUITE("new_feature");

    // 测试代码
    ASSERT_NUM_EQ(expected, actual);
    ASSERT_STR_EQ("expected", actual);

    END_TEST_SUITE();
}

// 在 main() 中添加
RUN_TEST(test_new_feature);
```

## 测试最佳实践

1. **测试隔离**: 每个测试应该独立运行，不依赖其他测试
2. **清理资源**: 使用 `setup_test_env()` 和 `cleanup_test_env()` 管理测试环境
3. **清晰命名**: 测试函数名称应清楚描述测试内容
4. **覆盖边界**: 测试正常情况、边界情况和错误情况
5. **快速执行**: 测试应该快速执行，避免不必要的延迟

## 常见问题

### 测试失败怎么办？

1. 查看失败的具体断言信息
2. 检查测试环境是否正确设置
3. 使用调试信息（如 `printf`）定位问题
4. 验证测试用例是否符合预期

### 测试编译错误

如果出现编译错误，请检查：
- 是否安装了必要的编译器和依赖
- `jsondo.c` 和 `cJSON.c` 是否存在
- 头文件路径是否正确

## 贡献指南

欢迎贡献新的测试用例！请确保：

1. 新测试遵循现有测试的风格
2. 测试有清晰的注释说明目的
3. 测试覆盖新功能或修复的问题
4. 所有测试都能通过

## 许可证

与主项目保持一致。
