@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 01：关闭指定进程 (taskkill)
echo ======================================================
echo.

set "TARGET_PROC="
set /p "TARGET_PROC=请输入要关闭的进程名或 PID (如 notepad.exe 或 1234): "
if not defined TARGET_PROC (
    echo [错误] 输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空
set "TRIM_PROC=%TARGET_PROC: =%"
if "%TRIM_PROC%"=="" (
    echo [错误] 输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 判断输入是否为纯数字 PID
set "IS_NUM=1"
for /f "delims=0123456789" %%i in ("!TRIM_PROC!") do set "IS_NUM=0"

if "!IS_NUM!"=="1" (
    set "KILL_ARG=/pid !TRIM_PROC!"
) else (
    set "KILL_ARG=/im !TRIM_PROC!"
)

echo.
echo [*] 正在终止进程 [!TRIM_PROC!] ...

REM 执行 taskkill 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
taskkill !KILL_ARG! /f

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 进程已成功终止。
) else (
    echo [失败] 进程终止未完成，错误码: %EXIT_CODE%
)

pause
endlocal
exit /b %EXIT_CODE%
