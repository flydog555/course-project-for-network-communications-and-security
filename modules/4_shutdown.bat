@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 04：远程/本地关闭与重启计算机 (shutdown)
echo ======================================================
echo.

REM 检查管理员权限（执行系统级关机/重启操作通常需要管理员或特权用户权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，关机/重启操作可能需要提权或远程凭据。
    echo.
)

REM 提示功能作用并展示操作选项
echo 请选择要执行的操作：
echo   [1] 关闭计算机 (Shutdown, /s)
echo   [2] 重启计算机 (Restart, /r)
echo   [3] 取消挂起的关机/重启计划 (Abort, /a)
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

if "!TRIM_MODE!"=="1" goto :CONFIRM_POWER
if "!TRIM_MODE!"=="2" goto :CONFIRM_POWER
if "!TRIM_MODE!"=="3" goto :OP_ABORT

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:CONFIRM_POWER
REM 设置操作类型参数与描述
if "!TRIM_MODE!"=="1" (
    set "ACTION_FLAG=/s"
    set "ACTION_NAME=关闭计算机"
) else (
    set "ACTION_FLAG=/r"
    set "ACTION_NAME=重启计算机"
)

echo.
echo 当前选定操作: [!ACTION_NAME!]
echo.

REM 设定延迟时间（秒）
set "TIMEOUT_SEC="
set /p "TIMEOUT_SEC=请输入倒计时延迟时间 (单位: 秒, 默认 60): "
if not defined TIMEOUT_SEC set "TIMEOUT_SEC=60"

REM 校验去除空格后是否为空或非纯数字
set "TRIM_TIMEOUT=%TIMEOUT_SEC: =%"
if "%TRIM_TIMEOUT%"=="" set "TRIM_TIMEOUT=60"

set "IS_NUM=1"
for /f "delims=0123456789" %%i in ("!TRIM_TIMEOUT!") do set "IS_NUM=0"
if "!IS_NUM!"=="0" (
    echo [警告] 输入的延迟时间非纯数字，自动使用默认值 60 秒。
    set "TRIM_TIMEOUT=60"
)

REM 设定关机/重启广播理由或提示信息
set "COMMENT_MSG="
set /p "COMMENT_MSG=请输入关机/重启原因提示 (默认: 系统管理员远程维护): "
if not defined COMMENT_MSG set "COMMENT_MSG=系统管理员远程维护"

set "TRIM_COMMENT=%COMMENT_MSG: =%"
if "%TRIM_COMMENT%"=="" set "COMMENT_MSG=系统管理员远程维护"

echo.
echo [*] 操作动作: !ACTION_NAME! (!ACTION_FLAG!)
echo [*] 延迟时间: !TRIM_TIMEOUT! 秒
echo [*] 提示信息: "!COMMENT_MSG!"
echo.

set "CONFIRM="
set /p "CONFIRM=是否确认执行 [!ACTION_NAME!]？(Y/N, 默认 N): "
if not defined CONFIRM set "CONFIRM=N"

set "TRIM_CONFIRM=%CONFIRM: =%"
if /i not "!TRIM_CONFIRM!"=="Y" (
    echo.
    echo [*] 操作已放弃。
    pause
    endlocal
    exit /b 0
)

echo.
echo [*] 正在向系统发送!ACTION_NAME!指令 ...

REM 执行 shutdown 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
shutdown !ACTION_FLAG! /t !TRIM_TIMEOUT! /c "!COMMENT_MSG!"

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] !ACTION_NAME!指令已成功发送。
    echo [提示] 计算机将在 !TRIM_TIMEOUT! 秒后执行操作。
    echo [提示] 如需取消，可重新运行本脚本选择 [3] 或在终端执行: shutdown /a
) else (
    echo [失败] 指令发送失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_ABORT
echo.
echo [*] 正在尝试取消系统中已挂起的关机或重启计划 ...

REM 执行 shutdown /a 取消命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
shutdown /a

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 已成功取消挂起的关机/重启计划。
) else (
    echo [提示] 取消未成功完成，错误码: %EXIT_CODE%
    echo [说明] 若当前本就无正在倒计时的关机任务，系统将返回错误码 1116 [无法中止关机]。
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal
exit /b %EXIT_CODE%
