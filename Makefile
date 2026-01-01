# Makefile for jsondo - Cross-platform build support

# 变量定义
CC ?= gcc
CFLAGS = -I./cJSON -Wall -O2
LDFLAGS = -lm
TARGET = jsondo
SRC = jsondo.c
CJSON_SRC = cJSON/cJSON.c
CJSON_HDR = cJSON/cJSON.h

# 测试相关变量
TEST_DIR = test
TEST_SRC = $(TEST_DIR)/test_jsondo.c
TEST_TARGET = $(TEST_DIR)/test_runner
TEST_CFLAGS = -I./cJSON -I./$(TEST_DIR) -Wall -O2

# 检测操作系统
ifeq ($(OS),Windows_NT)
    # Windows 环境
    EXE_EXT = .exe
    RM = del /Q
    MKDIR = mkdir
    INSTALL_DIR = $(USERPROFILE)\bin
else
    # Unix-like 环境 (Linux, macOS, etc.)
    EXE_EXT =
    RM = rm -f
    MKDIR = mkdir -p
    INSTALL_DIR = /usr/local/bin
endif

# 交叉编译 Windows (从 Linux 编译 Windows 版本)
ifeq ($(CROSS_COMPILE),1)
    # Windows 64位交叉编译
    override CC = x86_64-w64-mingw32-gcc
    EXE_EXT = .exe
    TARGET_FULL = $(TARGET)-win64$(EXE_EXT)
else ifeq ($(CROSS_COMPILE),32)
    # Windows 32位交叉编译
    override CC = i686-w64-mingw32-gcc
    EXE_EXT = .exe
    TARGET_FULL = $(TARGET)-win32$(EXE_EXT)
else
    TARGET_FULL = $(TARGET)$(EXE_EXT)
endif

# 默认目标
all: $(TARGET_FULL)

# 构建测试
test: $(TEST_TARGET)
	@echo "Running tests..."
	@$(TEST_TARGET)

# 构建测试可执行文件
$(TEST_TARGET): $(SRC) $(CJSON_SRC) $(CJSON_HDR) $(TEST_DIR)/test_framework.h $(TEST_SRC)
	$(CC) $(TEST_CFLAGS) -DJSONDO_NO_MAIN -o $(TEST_TARGET) $(CJSON_SRC) $(TEST_SRC) $(LDFLAGS)
	@echo "Test build complete: $(TEST_TARGET)"

# 交叉编译 Windows 64位版本
windows64:
	$(MAKE) CROSS_COMPILE=1

# 交叉编译 Windows 32位版本
windows32:
	$(MAKE) CROSS_COMPILE=32

# 交叉编译 Windows (64位，默认)
windows: windows64

# 编译目标
$(TARGET_FULL): $(SRC) $(CJSON_SRC) $(CJSON_HDR)
	$(CC) $(CFLAGS) -o $(TARGET_FULL) $(SRC) $(CJSON_SRC) $(LDFLAGS)
	@echo "Build complete: $(TARGET_FULL)"

# 清理
clean:
ifeq ($(OS),Windows_NT)
	-$(RM) $(TARGET_FULL) 2>nul
	-$(RM) cJSON\*.o 2>nul
	-$(RM) $(TEST_DIR)\test_runner.exe 2>nul
	-$(RM) test_data\*.* 2>nul
	-rmdir test_data 2>nul
else
	-$(RM) $(TARGET_FULL)
	-$(RM) cJSON/*.o
	-$(RM) $(TEST_TARGET)
	-$(RM) -rf test_data
endif
	@echo "Clean complete"

# 安装
install: $(TARGET_FULL)
ifeq ($(OS),Windows_NT)
	@echo "Installing $(TARGET) to $(INSTALL_DIR)..."
	@if not exist "$(INSTALL_DIR)" $(MKDIR) "$(INSTALL_DIR)"
	@copy /Y "$(TARGET_FULL)" "$(INSTALL_DIR)\$(TARGET)$(EXE_EXT)"
	@echo "Installation complete. You can now run 'jsondo' from anywhere."
	@echo "Note: Make sure $(INSTALL_DIR) is in your PATH."
else
	@echo "Installing $(TARGET) to $(INSTALL_DIR)..."
	install -d $(INSTALL_DIR)
	install -m 755 $(TARGET_FULL) $(INSTALL_DIR)/$(TARGET)
	@echo "Installation complete. You can now run 'jsondo' from anywhere."
endif

# 卸载
uninstall:
ifeq ($(OS),Windows_NT)
	@echo "Uninstalling $(TARGET) from $(INSTALL_DIR)..."
	-$(RM) "$(INSTALL_DIR)\$(TARGET)$(EXE_EXT)" 2>nul
	@echo "Uninstallation complete."
else
	@echo "Uninstalling $(TARGET) from $(INSTALL_DIR)..."
	rm -f $(INSTALL_DIR)/$(TARGET)
	@echo "Uninstallation complete."
endif

# 帮助信息
help:
	@echo "Available targets:"
	@echo "  all        - Build jsondo program (default)"
	@echo "  test       - Build and run unit tests"
	@echo "  windows    - Cross-compile Windows 64-bit version (from Linux)"
	@echo "  windows64  - Cross-compile Windows 64-bit version"
	@echo "  windows32  - Cross-compile Windows 32-bit version"
	@echo "  clean      - Remove built files"
	@echo "  install    - Install jsondo to system directory"
	@echo "  uninstall  - Remove jsondo from system directory"
	@echo "  help       - Show this help message"
	@echo ""
	@echo "Examples:"
	@echo "  make              - Build program for current platform"
	@echo "  make test         - Build and run unit tests"
	@echo "  make windows      - Cross-compile Windows version from Linux"
	@echo "  make windows64    - Cross-compile Windows 64-bit version"
	@echo "  make windows32    - Cross-compile Windows 32-bit version"
	@echo "  make install       - Install program"
	@echo "  make clean         - Remove built files"
ifeq ($(OS),Windows_NT)
	@echo ""
	@echo "Windows users:"
	@echo "  - Use 'gcc' from MinGW-w64 or TDM-GCC"
	@echo "  - Install to: $(INSTALL_DIR)"
	@echo "  - Add $(INSTALL_DIR) to your PATH"
else
	@echo ""
	@echo "Linux/macOS users:"
	@echo "  - Install to: $(INSTALL_DIR)"
	@echo "  - Use 'sudo make install' for system installation"
	@echo ""
	@echo "Cross-compilation (from Linux to Windows):"
	@echo "  - Install MinGW-w64: apt install mingw-w64 (Ubuntu/Debian)"
	@echo "  - or: sudo dnf install mingw64-gcc (Fedora)"
	@echo "  - or: sudo pacman -S mingw-w64-gcc (Arch)"
	@echo "  - Run: make windows"
	@echo "  - Output: jsondo-win64.exe"
endif

# 伪目标
.PHONY: all test clean install uninstall help
