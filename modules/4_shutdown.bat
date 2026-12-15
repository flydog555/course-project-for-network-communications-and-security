@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 04：远程/本地关闭与重启计算机 (4_shutdown.bat)
REM  所属分类：系统与进程安全管理
REM  设计思路：
REM    1. 封装 Windows 原生 shutdown 命令，支持关机(/s)、重启(/r)以及取消计划(/a)
REM    2. 设置默认 60 秒倒计时和二次确认提示，防止误操作直接断电导致数据丢失
REM    3. 对倒计时输入做纯数字校验，若用户输入非法字符则自动回退为 60 秒
REM ==============================================================================

echo ======================================================
echo           模块 04：远程/本地关闭与重启计算机 (shutdown)
echo ======================================================
echo.

REM 检查当前是否具备管理员权限（系统级电源管理通常需要特权账户）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，关机/重启操作可能需要提权或远程凭据。
    echo.
)

REM 展示电源控制选项
echo 请选择要执行的操作：
echo   [1] 关闭计算机 (Shutdown, /s)
echo   [2] 重启计算机 (Restart, /r)
echo   [3] 取消挂起的关机/重启计划 (Abort, /a)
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

if "!TRIM_MODE!"=="1" goto :CONFIRM_POWER
if "!TRIM_MODE!"=="2" goto :CONFIRM_POWER
if "!TRIM_MODE!"=="3" goto :OP_ABORT

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:CONFIRM_POWER
REM 根据选项设定对应的 shutdown 参数开关（/s 关机，/r 重启）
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

REM 设定延迟倒计时（留出缓冲时间，避免远程会话突然中断或来不及保存工作）
set "TIMEOUT_SEC="
set /p "TIMEOUT_SEC=请输入倒计时延迟时间 (单位: 秒, 默认 60): "
if not defined TIMEOUT_SEC set "TIMEOUT_SEC=60"

set "TRIM_TIMEOUT=%TIMEOUT_SEC: =%"
if "%TRIM_TIMEOUT%"=="" set "TRIM_TIMEOUT=60"

REM 利用 delims=0123456789 校验延迟秒数是否为纯数字，防止向 shutdown 传入非法参数
set "IS_NUM=1"
for /f "delims=0123456789" %%i in ("!TRIM_TIMEOUT!") do set "IS_NUM=0"
if "!IS_NUM!"=="0" (
    echo [警告] 输入的延迟时间非纯数字，自动使用默认值 60 秒。
    set "TRIM_TIMEOUT=60"
)

REM 设定关机/重启原因说明（会记录在系统事件日志并弹窗提示给目标机上的登录用户）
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

REM 危险操作默认值为 N（直接回车取消），避免手误触发关机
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

REM 调用本地 shutdown 命令（/t 指定延迟秒数，/c 指定广播原因提示）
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

REM 执行 shutdown /a 中止正在倒计时的关机或重启计划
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
endlocal & exit /b %EXIT_CODE%
