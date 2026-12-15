@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 09：刷新 DNS 缓存 (9_flush_dns.bat)
REM  所属分类：网络通信与安全防御
REM  通信安全原理：
REM    Windows 客户端会把查询过的域名-IP 映射缓存在本地以加快访问速度，但若本地缓存
REM    被恶意 DNS 投毒污染，或者在修复了被篡改的 hosts / 切换了 DNS 服务器后，
REM    旧的错误解析记录仍会生效。通过 ipconfig /flushdns 清空本地解析缓存，
REM    可以强制系统向受信任的 DNS 服务器重新发起解析，消除缓存投毒隐患。
REM ==============================================================================

echo ======================================================
echo           模块 09：刷新 DNS 缓存 (ipconfig /flushdns)
echo ======================================================
echo.

REM 检查管理员权限（其中“深度重置”里的 registerdns 需要管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，建议以管理员身份运行以获得完整权限。
    echo.
)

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

set "TRIM_MODE=%OP_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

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

REM 清空 DNS Client 服务中的本地解析缓存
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

REM 读取当前缓存中的域名解析记录，可用于排查是否存在异常域名指向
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

REM 分两步执行并分别记录返回值，方便区分是清空缓存失败还是重新注册失败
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
endlocal & exit /b %EXIT_CODE%