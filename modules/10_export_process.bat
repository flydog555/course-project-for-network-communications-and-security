@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 10：导出当前进程状态 (10_export_process.bat)
REM  所属分类：网络通信与安全防御 / 主机进程审计
REM  实现思路：
REM    1. 提供标准模式、详细审计模式(/v，含用户名与窗口标题)和按进程名筛选模式(/fi)
REM    2. 利用 tasklist 原生支持的 /fo table 与 /fo csv 参数，同步输出 TXT 表格与 CSV 数据表
REM    3. 通过统计 CSV 除去表头后的行数得出精确进程实例数量，最后支持即时预览与校验
REM ==============================================================================

echo ======================================================
echo           模块 10：导出进程状态 (tasklist)
echo ======================================================
echo.

REM 检查管理员权限（详细模式 /v 下部分高权限系统进程所属用户需管理员身份才能显示）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，部分系统级进程信息可能受限。
    echo.
)

echo 本模块将当前系统的进程状态导出为 TXT 与 CSV 双格式文件：
echo   - 易读文本表格 (.txt): 人类可读排版，包含映象名称、PID、会话名、内存使用等
echo   - 结构化报表 (.csv): 标准逗号分隔符格式，便于 Excel、数据库及安全分析工具解析
echo.

echo 请选择进程信息导出模式：
echo   [1] 导出标准进程信息 (基本模式: 映像名/PID/会话/内存使用) [默认]
echo   [2] 导出安全审计详细进程信息 (详细模式 /v: 含所属用户/CPU时间/窗口标题)
echo   [3] 筛选指定进程导出 (支持按进程名过滤，如 svchost.exe)
echo.

set "EXPORT_MODE="
set /p "EXPORT_MODE=请输入选项编号 (1-3, 默认 1): "
if not defined EXPORT_MODE set "EXPORT_MODE=1"

set "TRIM_MODE=%EXPORT_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

REM 根据用户选择拼装 tasklist 的附加参数
set "TASKLIST_ARG="
if "!TRIM_MODE!"=="1" (
    set "TASKLIST_ARG="
    set "MODE_DESC=标准模式"
) else if "!TRIM_MODE!"=="2" (
    set "TASKLIST_ARG=/v"
    set "MODE_DESC=安全审计详细模式"
) else if "!TRIM_MODE!"=="3" (
    set "FILTER_NAME="
    set /p "FILTER_NAME=请输入要筛选的进程映像名 (如 cmd.exe, 支持通配符 *): "
    if not defined FILTER_NAME (
        echo [错误] 筛选进程名不能为空！
        pause
        endlocal
        exit /b 1
    )
    set "TRIM_FILTER=!FILTER_NAME: =!"
    if "!TRIM_FILTER!"=="" (
        echo [错误] 筛选进程名不能为空！
        pause
        endlocal
        exit /b 1
    )
    REM /fi 用于按映像名称筛选，支持 * 通配符匹配
    set "TASKLIST_ARG=/fi "IMAGENAME eq !TRIM_FILTER!""
    set "MODE_DESC=筛选模式[!TRIM_FILTER!]"
) else (
    echo [错误] 无效的选项编号: !TRIM_MODE!
    pause
    endlocal
    exit /b 1
)

REM 生成标准时间戳 (YYYYMMDD_HHMMSS)：优先 PowerShell，依次兜底 WMIC 和纯批处理日期解析
set "TIMESTAMP="
for /f "usebackq tokens=*" %%a in (`powershell -NoProfile -Command "Get-Date -Format 'yyyyMMdd_HHmmss'" 2^>nul`) do (
    set "TIMESTAMP=%%a"
)

if not defined TIMESTAMP (
    for /f "tokens=2 delims==" %%I in ('wmic os get localdatetime /value 2^>nul') do (
        set "L_DT=%%I"
        set "TIMESTAMP=!L_DT:~0,8!_!L_DT:~8,6!"
    )
)

if not defined TIMESTAMP (
    for %%d in (%date%) do (
        for /f "tokens=1-3 delims=/-. " %%x in ("%%d") do (
            if "%%z" neq "" (
                set "Y=%%x"
                set "M=0%%y"
                set "D=0%%z"
                set "M=!M:~-2!"
                set "D=!D:~-2!"
                set "RAW_DATE=!Y!!M!!D!"
            )
        )
    )
    set "RAW_TIME=%time: =0%"
    set "TIMESTAMP=!RAW_DATE!_!RAW_TIME:~0,2!!RAW_TIME:~3,2!!RAW_TIME:~6,2!"
)

REM 确定并自动创建报表输出目录（项目目录不可用时降级到同级 reports 或系统 TEMP）
set "REPORT_DIR=%~dp0..\output\reports"
if not exist "!REPORT_DIR!" (
    mkdir "!REPORT_DIR!" >nul 2>&1
)
if not exist "!REPORT_DIR!" (
    set "REPORT_DIR=%~dp0reports"
    if not exist "!REPORT_DIR!" mkdir "!REPORT_DIR!" >nul 2>&1
)
if not exist "!REPORT_DIR!" (
    set "REPORT_DIR=%TEMP%"
)

for %%D in ("!REPORT_DIR!") do set "REPORT_DIR=%%~fD"

set "OUT_TXT=!REPORT_DIR!\Process_Report_!TIMESTAMP!.txt"
set "OUT_CSV=!REPORT_DIR!\Process_Report_!TIMESTAMP!.csv"

echo.
echo [*] 开始生成进程状态报表 [!MODE_DESC!] ...
echo [*] 输出目标目录: !REPORT_DIR!

set "EXIT_CODE=0"

REM 1. 使用 /fo table 导出对齐的文本表格，适合直接打开阅读
echo [*] 正在导出文本表格报表 (TXT) ...
tasklist !TASKLIST_ARG! /fo table > "!OUT_TXT!"
set "ERR_TXT=%errorlevel%"

REM 2. 使用 /fo csv 导出标准的逗号分隔格式，适合用 Excel 或安全分析脚本继续处理
echo [*] 正在导出结构化数据报表 (CSV) ...
tasklist !TASKLIST_ARG! /fo csv > "!OUT_CSV!"
set "ERR_CSV=%errorlevel%"

REM 检查生成的 TXT 与 CSV 文件是否确实存在且非空
if not exist "!OUT_TXT!" (
    set "ERR_TXT=1"
) else (
    for %%F in ("!OUT_TXT!") do if %%~zF equ 0 set "ERR_TXT=1"
)

if not exist "!OUT_CSV!" (
    set "ERR_CSV=1"
) else (
    for %%F in ("!OUT_CSV!") do if %%~zF equ 0 set "ERR_CSV=1"
)

if !ERR_TXT! equ 0 if !ERR_CSV! equ 0 (
    set "EXIT_CODE=0"
) else (
    set "EXIT_CODE=1"
)

echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 进程状态报表已成功导出！
    echo   - 文本报表文件: !OUT_TXT!
    echo   - 数据报表文件: !OUT_CSV!
    
    REM skip=1 跳过 CSV 第一行表头，统计实际导出的进程实例个数
    set "PROC_COUNT=0"
    for /f "usebackq skip=1" %%k in ("!OUT_CSV!") do set /a PROC_COUNT+=1
    echo [统计] 当前共捕获并记录了 !PROC_COUNT! 个进程实例。
    echo.
    
    set "VIEW_NOW="
    set /p "VIEW_NOW=是否在当前控制台预览进程报表？(Y/N, 默认 N): "
    if not defined VIEW_NOW set "VIEW_NOW=N"
    set "TRIM_VIEW=!VIEW_NOW: =!"
    if /i "!TRIM_VIEW!"=="Y" (
        echo.
        echo ===================== 报表内容预览 =====================
        type "!OUT_TXT!"
        echo.
        echo =======================================================
    )
) else (
    echo [失败] 进程状态导出异常！
    if !ERR_TXT! neq 0 (
        echo   [错误] TXT 文本表格导出失败或内容为空。
        if exist "!OUT_TXT!" del /f /q "!OUT_TXT!" >nul 2>&1
    )
    if !ERR_CSV! neq 0 (
        echo   [错误] CSV 数据文件导出失败或内容为空。
        if exist "!OUT_CSV!" del /f /q "!OUT_CSV!" >nul 2>&1
    )
    echo   [提示] 请检查是否具备管理员权限或系统 RPC/WMI 服务是否正常。
)

pause
endlocal & exit /b %EXIT_CODE%
