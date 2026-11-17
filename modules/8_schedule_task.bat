@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo       模块 08：指定时间执行程序 (schtasks)
echo ======================================================
echo.

REM 检查管理员权限（创建与管理计划任务通常需要系统管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，创建或操作计划任务可能失败或需要提权。
    echo.
)

REM 提示功能作用并展示操作选项
echo 本模块用于在系统中配置与调度定时执行任务：
echo   - 支持设定单次 (ONCE) 或周期性执行指定程序
echo   - 适用于自动化安全巡检、定时报表抓取、定期维护脚本运行
echo.
echo 请选择要执行的操作：
echo   [1] 创建定时执行程序任务 (默认)
echo   [2] 查看已存在的定时任务状态 (schtasks /query)
echo   [3] 立即运行已配置的定时任务 (schtasks /run)
echo   [4] 删除指定的定时任务 (schtasks /delete)
echo   [0] 取消操作并返回
echo.

set "OP_MODE="
set /p "OP_MODE=请输入选项编号 (0-4, 默认 1): "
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

if "!TRIM_MODE!"=="1" goto :OP_CREATE
if "!TRIM_MODE!"=="2" goto :OP_QUERY
if "!TRIM_MODE!"=="3" goto :OP_RUN
if "!TRIM_MODE!"=="4" goto :OP_DELETE

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:OP_CREATE
echo.
REM 1. 输入任务唯一名称
set "TASK_NAME="
set /p "TASK_NAME=请输入任务标识名称 (如 SecTask_Report): "
if not defined TASK_NAME (
    echo.
    echo [错误] 任务名称不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_NAME=%TASK_NAME: =%"
if "%TRIM_NAME%"=="" (
    echo.
    echo [错误] 任务名称不能为空！
    pause
    endlocal
    exit /b 1
)

REM 2. 输入要执行的程序路径或命令
set "TASK_RUN="
set /p "TASK_RUN=请输入要执行的程序完整路径或命令 (如 C:\Windows\System32\calc.exe): "
if not defined TASK_RUN (
    echo.
    echo [错误] 程序路径不能为空！
    pause
    endlocal
    exit /b 1
)

REM 去除首尾可能包含的双引号
set "TRIM_RUN=!TASK_RUN:"=!"
if "%TRIM_RUN%"=="" (
    echo.
    echo [错误] 程序路径不能为空！
    pause
    endlocal
    exit /b 1
)

REM 3. 选择执行触发周期
echo.
echo 请选择计划触发周期：
echo   [1] 仅单次执行 (ONCE, 默认)
echo   [2] 每日定时执行 (DAILY)
echo   [3] 每小时执行一次 (HOURLY)
echo   [4] 系统启动时执行 (ONSTART)
echo   [5] 用户登录时执行 (ONLOGON)
echo.

set "SC_CHOICE="
set /p "SC_CHOICE=请输入周期编号 (1-5, 默认 1): "
if not defined SC_CHOICE set "SC_CHOICE=1"

set "TRIM_SC=%SC_CHOICE: =%"
if "%TRIM_SC%"=="" set "TRIM_SC=1"

set "SC_TYPE=ONCE"
if "!TRIM_SC!"=="1" set "SC_TYPE=ONCE"
if "!TRIM_SC!"=="2" set "SC_TYPE=DAILY"
if "!TRIM_SC!"=="3" set "SC_TYPE=HOURLY"
if "!TRIM_SC!"=="4" set "SC_TYPE=ONSTART"
if "!TRIM_SC!"=="5" set "SC_TYPE=ONLOGON"

REM 对于 ONSTART 和 ONLOGON，无需指定具体时间
set "TIME_PARAM="
if "!SC_TYPE!"=="ONCE" goto :INPUT_TIME
if "!SC_TYPE!"=="DAILY" goto :INPUT_TIME
if "!SC_TYPE!"=="HOURLY" goto :INPUT_TIME
goto :CONFIRM_CREATE

:INPUT_TIME
echo.
set "START_TIME="
set /p "START_TIME=请输入执行时间 (24小时制 HH:mm, 如 14:30, 留空默认为当前时间后3分钟): "
if not defined START_TIME (
    REM 获取当前系统时间并默认向后偏移 3 分钟
    for /f "tokens=1-2 delims=:." %%a in ("%time: =0%") do (
        set /a "CALC_M=1%%b - 100 + 3"
        set /a "CALC_H=1%%a - 100"
        if !CALC_M! geq 60 (
            set /a "CALC_M=!CALC_M! - 60"
            set /a "CALC_H=!CALC_H! + 1"
            if !CALC_H! geq 24 set /a "CALC_H=0"
        )
        if !CALC_H! lss 10 (set "PAD_H=0!CALC_H!") else (set "PAD_H=!CALC_H!")
        if !CALC_M! lss 10 (set "PAD_M=0!CALC_M!") else (set "PAD_M=!CALC_M!")
        set "START_TIME=!PAD_H!:!PAD_M!"
    )
    echo [*] 已自动设定执行时间为: !START_TIME!
)

REM 校验去除空格后的时间
set "TRIM_TIME=%START_TIME: =%"
if "%TRIM_TIME%"=="" set "TRIM_TIME=12:00"
set "TIME_PARAM=/st !TRIM_TIME!"

:CONFIRM_CREATE
echo.
echo [*] 任务名称: [!TRIM_NAME!]
echo [*] 执行程序: [!TRIM_RUN!]
echo [*] 触发频率: [!SC_TYPE!]
if defined TIME_PARAM echo [*] 触发时间: [!TRIM_TIME!]
echo.

set "CONFIRM="
set /p "CONFIRM=是否确认创建该定时任务？(Y/N, 默认 Y): "
if not defined CONFIRM set "CONFIRM=Y"

set "TRIM_CONFIRM=%CONFIRM: =%"
if /i "!TRIM_CONFIRM!"=="N" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

echo.
echo [*] 正在向系统注册定时计划任务 ...

REM 执行 schtasks /create 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
REM 使用 /f 参数覆盖同名旧任务，/rl HIGHEST 允许提权运行
schtasks /create /tn "!TRIM_NAME!" /tr "\"!TRIM_RUN!\"" /sc !SC_TYPE! !TIME_PARAM! /rl HIGHEST /f

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 定时任务 [!TRIM_NAME!] 已成功创建并生效。
    echo [说明] 任务将按照设定的策略 (!SC_TYPE!) 在后台自动调度执行。
) else (
    echo [失败] 定时任务创建失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_QUERY
echo.
set "QUERY_NAME="
set /p "QUERY_NAME=请输入要查询的任务名称 (直接回车列出用户自定义任务): "

echo.
echo [*] 正在检索计划任务状态 ...
echo ----------------------------------------------------------------------

REM 执行 schtasks /query 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
if defined QUERY_NAME (
    set "TRIM_QNAME=%QUERY_NAME: =%"
    schtasks /query /tn "!TRIM_QNAME!" /fo TABLE /v
) else (
    schtasks /query /fo TABLE | findstr /i /v /c:"Microsoft" /c:"==" /c:"文件夹:"
)

set "EXIT_CODE=%errorlevel%"
echo ----------------------------------------------------------------------
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 计划任务检索完毕。
) else (
    echo [提示] 未找到指定任务或检索出现异常，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_RUN
echo.
set "RUN_NAME="
set /p "RUN_NAME=请输入要立即触发运行的任务名称: "
if not defined RUN_NAME (
    echo.
    echo [错误] 任务名称不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_RNAME=%RUN_NAME: =%"
if "%TRIM_RNAME%"=="" (
    echo.
    echo [错误] 任务名称不能为空！
    pause
    endlocal
    exit /b 1
)

echo.
echo [*] 正在立即启动任务 [!TRIM_RNAME!] ...

REM 执行 schtasks /run 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
schtasks /run /tn "!TRIM_RNAME!"

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 定时任务 [!TRIM_RNAME!] 已成功触发启动。
) else (
    echo [失败] 触发任务运行失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_DELETE
echo.
set "DEL_NAME="
set /p "DEL_NAME=请输入要删除的任务名称: "
if not defined DEL_NAME (
    echo.
    echo [错误] 任务名称不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_DNAME=%DEL_NAME: =%"
if "%TRIM_DNAME%"=="" (
    echo.
    echo [错误] 任务名称不能为空！
    pause
    endlocal
    exit /b 1
)

echo.
set "CONFIRM="
set /p "CONFIRM=是否确认彻底删除计划任务 [!TRIM_DNAME!]？(Y/N, 默认 N): "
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
echo [*] 正在删除定时任务 [!TRIM_DNAME!] ...

REM 执行 schtasks /delete 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
schtasks /delete /tn "!TRIM_DNAME!" /f

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 计划任务 [!TRIM_DNAME!] 已成功删除。
) else (
    echo [失败] 删除任务失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal
exit /b %EXIT_CODE%
