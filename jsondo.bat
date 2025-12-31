@echo off
REM jsondo.bat - 自动选择合适架构运行的批处理文件
REM 用于 Windows 平台，根据系统架构自动选择 32 位或 64 位版本

REM 检测处理器架构
IF "%PROCESSOR_ARCHITECTURE%"=="AMD64" (
    set "EXE_NAME=jsondo-win64.exe"
) ELSE (
    set "EXE_NAME=jsondo-win32.exe"
)

REM 检查可执行文件是否存在
IF NOT EXIST "%EXE_NAME%" (
    echo 错误: 找不到 %EXE_NAME%
    echo.
    echo 请先运行以下命令编译对应版本:
    echo   - Linux/macOS: make windows64 或 make windows32
    echo   - Windows: make (需要安装 MinGW-w64)
    pause
    exit /b 1
)

REM 运行对应的可执行文件并传递所有参数
"%EXE_NAME%" %*
