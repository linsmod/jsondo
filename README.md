# jsondo

一个基于JSON格式的文件操作工具，用于安全、高效地执行文件内容替换操作。

## 功能特点

- ✅ **JSON格式命令**：使用JSON文件定义替换操作，结构清晰易读
- ✅ **精确匹配**：支持字符串级别的精确匹配，包括空格、TAB和换行符
- ✅ **批量执行**：支持一次性执行多个命令文件
- ✅ **容错机制**：提供前向/后向扫描功能，提高查找成功率
- ✅ **自动备份**：执行前自动备份原文件和命令文件
- ✅ **特殊文件支持**：支持JavaScript/TypeScript模板字符串的转义换行符处理

## 安装

### 从源码编译

#### Linux / macOS

```bash
git clone <repository_url>
cd jsondo
make
sudo make install
```

#### Windows (使用 MinGW 或 TDM-GCC)

```cmd
git clone <repository_url>
cd jsondo
make
make install
```

或者在 Visual Studio 开发者命令提示符中使用 `cl` 编译：

```cmd
cl /I.\cJSON jsondo.c cJSON\cJSON.c
```

#### 交叉编译 (从 Linux/macOS 编译 Windows 版本)

在 Linux/macOS 上交叉编译 Windows 版本，需要先安装 MinGW-w64 工具链。

**安装 MinGW-w64:**

Ubuntu/Debian:
```bash
sudo apt update
sudo apt install mingw-w64
```

Fedora/RHEL:
```bash
sudo dnf install mingw64-gcc
```

Arch Linux:
```bash
sudo pacman -S mingw-w64-gcc
```

macOS (使用 Homebrew):
```bash
brew install mingw-w64
```

**交叉编译 Windows 版本:**

编译 Windows 64 位版本:
```bash
make windows64
# 或
make windows
```

编译 Windows 32 位版本:
```bash
make windows32
```

编译后的可执行文件:
- `jsondo-win64.exe` - Windows 64 位版本
- `jsondo-win32.exe` - Windows 32 位版本

**Windows 使用说明:**

在 Windows 上，可以使用 `jsondo.bat` 批处理文件自动选择合适的架构运行：

```cmd
jsondo.bat -f command.json
```

`jsondo.bat` 会根据系统架构自动选择对应的可执行文件（64位系统使用 `jsondo-win64.exe`，32位系统使用 `jsondo-win32.exe`）。

### 卸载

#### Linux / macOS

```bash
sudo make uninstall
```

#### Windows

```cmd
make uninstall
```

## 使用方法

### 基本语法

```bash
jsondo -f <command.json>
```

批量执行多个命令文件：

```bash
jsondo -f command1.json command2.json command3.json ...
```

### 查看帮助

```bash
jsondo -h
```

## 命令格式

### 1. replace_by_content - 替换文件中的指定文本

用于替换文件中的特定内容，适用于函数重写、文本修改等场景。

```json
{
  "commands": [
    {
      "call": "replace_by_content",
      "title": "替换文件中的旧文本",
      "args": {
        "file": "path/to/file.txt",
        "old_str": "旧文本内容",
        "new_str": "新文本内容",
        "startLine": 5,
        "backward_scan_limit": 10
      }
    }
  ]
}
```

**参数说明：**

- `call`（必须）：命令类型，值为 `"replace_by_content"`
- `title`（可选）：命令标题，用于在控制台中区分不同命令
- `file`（必须）：目标文件路径
- `old_str`（必须）：要替换的旧文本内容
- `new_str`（必须）：新的文本内容
- `startLine`（可选，默认1）：执行搜索匹配的起始行号（从1开始，支持负数表示倒数第n行）
- `backward_scan_limit`（可选，默认10）：以startLine为初始行，反向尝试的行数

### 2. rewrite - 按行号范围重写内容

适用于需要替换大量内容时，通过指定行号范围生成替换命令。该命令会生成一个`replace_by_content`命令，需要手动确认后执行。

```json
{
  "commands": [
    {
      "call": "rewrite",
      "title": "重写函数实现",
      "args": {
        "file": "path/to/file.txt",
        "startLine": 5,
        "endLine": 10,
        "new_str": "新的多行内容"
      }
    }
  ]
}
```

**参数说明：**

- `call`（必须）：命令类型，值为 `"rewrite"`
- `title`（可选）：命令标题
- `file`（必须）：目标文件路径
- `startLine`（必须）：开始行号（从1开始）
- `endLine`（必须）：结束行号（从1开始），设为 `-1` 表示替换到文件末尾
- `new_str`（必须）：新的多行内容

**工作流程：**

1. 执行`rewrite`命令后，工具会读取指定行号范围的内容
2. 生成一个`replace_by_content`命令文件，保存为`.jsondo/generated_`开头的随机文件名
3. 显示预览命令JSON，供用户确认
4. 用户需要手动执行生成的命令文件：`jsondo -f .jsondo/generated_xxxxxx`

## 使用示例

### 示例1：简单文本替换

```json
{
  "commands": [
    {
      "call": "replace_by_content",
      "title": "修改配置文件",
      "args": {
        "file": "config.json",
        "old_str": "\"port\": 3000",
        "new_str": "\"port\": 8080"
      }
    }
  ]
}
```

### 示例2：多行代码替换

使用`rewrite`命令重写函数：

```json
{
  "commands": [
    {
      "call": "rewrite",
      "title": "重写calculate函数",
      "args": {
        "file": "src/math.js",
        "startLine": 10,
        "endLine": 20,
        "new_str": "function calculate(a, b) {\n  return a * b + 1;\n}"
      }
    }
  ]
}
```

执行后会生成预览命令，确认后执行：

```bash
# 1. 首先执行rewrite命令生成预览
jsondo -f rewrite_calculate.json

# 2. 查看预览后，执行生成的命令
jsondo -f .jsondo/generated_xxxxxx
```

### 示例3：批量执行多个命令

命令文件 `fix_issues.json`：

```json
{
  "commands": [
    {
      "call": "replace_by_content",
      "title": "修复Bug #1",
      "args": {
        "file": "src/main.js",
        "old_str": "const x = 1",
        "new_str": "const x = 2"
      }
    },
    {
      "call": "replace_by_content",
      "title": "修复Bug #2",
      "args": {
        "file": "src/utils.js",
        "old_str": "return false",
        "new_str": "return true"
      }
    }
  ]
}
```

执行：

```bash
jsondo -f fix_issues.json
```

输出：

```
Eval command `修复Bug #1` from fix_issues.json
=== 修复Bug #1 ===
Replaced at line 15, deleted 1 lines, inserted 1 lines
=== 修复Bug #2 ===
Replaced at line 23, deleted 1 lines, inserted 1 lines
[OK] All changes from fix_issues.json[deleted] are applied.
```

## 工作原理

### 自动备份

jsondo 会自动执行以下备份操作：

1. **命令文件备份**：成功执行后将命令文件备份到 `.jsondo/jsondo.lastApplied`
2. **原文件备份**：修改前会将原文件备份到 `.jsondo/jsondo.lastbackup`

### 特殊处理

- **换行符规范化**：自动将 Windows 风格换行符（`\r\n`）转换为 Unix 风格（`\n`）
- **JS/TS/TSX 模板字符串支持**：对包含反引号的文件，支持识别转义的换行符（`\n`、`\r\n`）进行正确的行分割

## 注意事项

- 文本匹配必须完全一致，包括所有空格、TAB符号、标点符号和转义字符
- 增加 `backward_scan_limit` 可以提高查找成功率
- 建议先在备份文件上测试，确认无误后再应用到生产环境
- 批量执行时，如果其中一个命令失败，后续命令将不会执行

## 依赖

- **cJSON**：用于JSON解析（已包含在项目中）
- **编译器**：
  - Linux/macOS：GCC 或 Clang
  - Windows：MinGW-w64、TDM-GCC 或 MSVC (cl.exe)

## 许可证

详见 [LICENSE.txt](LICENSE.txt)

## 贡献

欢迎提交 Issue 和 Pull Request！
