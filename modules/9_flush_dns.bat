@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 09：刷新 DNS 缓存 (ipconfig /flushdns)
echo ======================================================
echo.

REM 检查管理员权限（刷新与重置 DNS 服务建议管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，建议以管理员身份运行以获得完整权限。
    echo.
)

REM 提示功能作用并展示操作选项
echo 本模块用于维护本地 DNS 解析缓存：
echo   - 清除本地 DNS 解析客户端缓存记录
echo   - 防范与消除 DNS 投毒污染及恶意劫持条目
echo   - 强制网络客户端向受信任 DNS 服务器重新请求最新 IP 映射
echo.
echo 请选择要执行的操作：
echo   [1] 立即刷新本地 DNS 解析缓存 (默认)
echo   [2] 查看当前本地 DNS 解析缓存条目 (displaydns)
echo   [3] 深度重置 (刷新缓存并重新注册 DNS 名称)
echo   [0] 取消操作并返回
echo.

set "OP_MODE="
set /p "OP_MODE=请输入选项编号 (0-3, 默认 1): "
if not defined OP_MODE set "OP_MODE=1"

REM 校验去除空格后的选项
set "TRIM_MODE=%OP_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

REM 校验是否取消操作
if "!TRIM_MODE!"=="0" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

if "!TRIM_MODE!"=="1" goto :OP_FLUSH
if "!TRIM_MODE!"=="2" goto :OP_DISPLAY
if "!TRIM_MODE!"=="3" goto :OP_FLUSH_REGISTER

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:OP_FLUSH
echo.
echo [*] 正在刷新本地 DNS 解析缓存 ...

REM 执行 ipconfig /flushdns 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
ipconfig /flushdns

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] DNS 解析缓存已成功刷新。
    echo [说明] 本地历史解析记录已清空，可有效清除过期解析或潜在 DNS 投毒条目。
) else (
    echo [失败] 刷新 DNS 缓存未成功完成，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_DISPLAY
echo.
echo [*] 正在读取当前本地 DNS 解析缓存条目 ...
echo ------------------------------------------------------

REM 执行 displaydns 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
ipconfig /displaydns
set "EXIT_CODE=%errorlevel%"

echo ------------------------------------------------------
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 当前本地 DNS 缓存条目读取完毕。
    echo [说明] 若上方无输出或提示无法显示，说明当前本地 DNS 缓存为空。
) else (
    echo [失败] 读取 DNS 缓存条目失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_FLUSH_REGISTER
echo.
echo [*] 正在执行 DNS 深度重置 (刷新缓存并重新注册 DNS) ...
echo.

REM 执行 flushdns 与 registerdns 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
echo [*] 步骤 1/2: 正在刷新本地 DNS 解析缓存 ...
ipconfig /flushdns
set "FLUSH_CODE=%errorlevel%"

echo.
echo [*] 步骤 2/2: 正在重新向 DNS 服务器注册本地计算机名称与 IP (ipconfig /registerdns) ...
ipconfig /registerdns
set "REG_CODE=%errorlevel%"

echo.
if %FLUSH_CODE% equ 0 (
    if %REG_CODE% equ 0 (
        set "EXIT_CODE=0"
        echo [成功] DNS 解析缓存已成功刷新，并已发起 DNS 重新注册请求。
        echo [说明] 重新注册过程已在后台启动，可在 Windows 系统事件查看器中查看详细进度。
    ) else (
        set "EXIT_CODE=%REG_CODE%"
        echo [警告] DNS 缓存刷新成功，但重新注册 DNS 返回状态码: %REG_CODE%
        echo [提示] 重新向 DNS 注册通常需要管理员权限，请确认是否以管理员身份运行。
    )
) else (
    set "EXIT_CODE=%FLUSH_CODE%"
    echo [失败] 刷新 DNS 缓存失败，错误码: %FLUSH_CODE%
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal
exit /b %EXIT_CODE%