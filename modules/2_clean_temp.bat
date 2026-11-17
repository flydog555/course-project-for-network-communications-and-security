@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 02：清理系统垃圾文件 (del/rd)
echo ======================================================
echo.

REM 检查管理员权限（系统核心临时目录清理需管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，部分系统级垃圾文件可能无法清理。
    echo.
)

REM 提示清理范围并接收用户确认
echo 本模块将清理以下系统临时与垃圾文件：
echo   - 当前用户临时目录 (%%TEMP%%)
echo   - 系统核心临时目录 (%%SystemRoot%%\Temp)
echo   - 系统运行日志与临时残留 (*.tmp / *.log)
echo.

set "CONFIRM="
set /p "CONFIRM=是否确认开始清理系统垃圾文件？(Y/N, 默认 Y): "
if not defined CONFIRM set "CONFIRM=Y"

REM 校验去除空格后是否取消
set "TRIM_CONFIRM=%CONFIRM: =%"
if /i "!TRIM_CONFIRM!"=="N" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

echo.
echo [*] 正在开始清理系统垃圾与临时文件 ...

REM 执行清理操作（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
set "EXIT_CODE=0"

REM 1. 清理当前用户临时目录
if defined TEMP (
    echo [*] 正在清理用户临时目录 [!TEMP!] ...
    del /f /s /q /a "%TEMP%\*.*" >nul 2>&1
    for /d %%p in ("%TEMP%\*") do rd /s /q "%%p" >nul 2>&1
)

REM 2. 清理系统核心临时目录
if defined SystemRoot (
    echo [*] 正在清理系统核心临时目录 [!SystemRoot!\Temp] ...
    del /f /s /q /a "%SystemRoot%\Temp\*.*" >nul 2>&1
    for /d %%p in ("%SystemRoot%\Temp\*") do rd /s /q "%%p" >nul 2>&1
)

REM 3. 清理系统日志与扩展临时文件
if defined SystemRoot (
    echo [*] 正在清理系统根日志与临时缓存文件 ...
    del /f /q "%SystemRoot%\*.tmp" >nul 2>&1
    del /f /q "%SystemRoot%\*.log" >nul 2>&1
)

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 系统垃圾文件清理已顺利完成。
    echo [说明] 正在被系统或程序占用的文件已自动安全跳过。
) else (
    echo [失败] 清理过程存在异常，错误码: %EXIT_CODE%
)

pause
endlocal
exit /b %EXIT_CODE%
