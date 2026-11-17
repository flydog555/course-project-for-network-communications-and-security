@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 07：查看网络状态 (netstat)
echo ======================================================
echo.

REM 检查管理员权限（完整提取网络连接所有者与状态推荐管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，部分网络连接详细信息可能受限。
    echo.
)

REM 提示导出范围与格式说明
echo 本模块将当前系统的网络连接状态导出为 TXT 与 CSV 双格式文件：
echo   - 原始文本镜像 (.txt): 完整保留 netstat 原生排版，便于直接阅览
echo   - 结构化报表 (.csv): 逐行解析提取协议、本地地址、外部地址、状态、PID，便于分析
echo.

REM 显示导出模式并接收用户选择
echo 请选择网络状态导出模式：
echo   [1] 导出全部网络连接与监听端口 (标准模式: TCP + UDP) [默认]
echo   [2] 仅导出正在监听的端口 (安全审计模式: LISTENING 状态)
echo   [3] 仅导出已建立的外部通信连接 (网络排查模式: ESTABLISHED 状态)
echo   [4] 筛选指定端口或 IP (自定义筛选模式: 如 80 或 192.168)
echo.

set "EXPORT_MODE="
set /p "EXPORT_MODE=请输入选项编号 (1-4, 默认 1): "
if not defined EXPORT_MODE set "EXPORT_MODE=1"

REM 校验去除空格后的选项
set "TRIM_MODE=%EXPORT_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

set "FILTER_KEYWORD="
if "!TRIM_MODE!"=="1" (
    set "MODE_DESC=标准模式 (全部连接)"
    goto :START_EXPORT
)
if "!TRIM_MODE!"=="2" (
    set "FILTER_KEYWORD=LISTENING"
    set "MODE_DESC=监听端口安全审计模式 [LISTENING]"
    goto :START_EXPORT
)
if "!TRIM_MODE!"=="3" (
    set "FILTER_KEYWORD=ESTABLISHED"
    set "MODE_DESC=外联活动会话模式 [ESTABLISHED]"
    goto :START_EXPORT
)
if "!TRIM_MODE!"=="4" (
    goto :PROMPT_FILTER
)

echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:PROMPT_FILTER
set "FILTER_INPUT="
set /p "FILTER_INPUT=请输入要筛选的端口或 IP (如 443 或 192.168): "
if not defined FILTER_INPUT (
    echo [错误] 筛选关键词不能为空！
    pause
    endlocal
    exit /b 1
)
set "FILTER_KEYWORD=!FILTER_INPUT: =!"
if "!FILTER_KEYWORD!"=="" (
    echo [错误] 筛选关键词不能为空！
    pause
    endlocal
    exit /b 1
)
set "MODE_DESC=自定义筛选模式 [!FILTER_KEYWORD!]"

:START_EXPORT

REM 获取跨系统/跨区域标准时间戳 (格式: YYYYMMDD_HHMMSS)
set "TIMESTAMP="
for /f "usebackq tokens=*" %%a in (`powershell -NoProfile -Command "Get-Date -Format 'yyyyMMdd_HHmmss'" 2^>nul`) do (
    set "TIMESTAMP=%%a"
)

REM 兜底方案1: 尝试通过 wmic 提取无视区域设置的 ISO 标准时间戳
if not defined TIMESTAMP (
    for /f "tokens=2 delims==" %%I in ('wmic os get localdatetime /value 2^>nul') do (
        set "L_DT=%%I"
        set "TIMESTAMP=!L_DT:~0,8!_!L_DT:~8,6!"
    )
)

REM 兜底方案2: 纯批处理提取纯数字构建时间戳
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

REM 确定报表输出目录并自动创建（符合项目 output\reports 目录规范与临时运行降级机制）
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

REM 规范化绝对路径
for %%D in ("!REPORT_DIR!") do set "REPORT_DIR=%%~fD"

set "OUT_TXT=!REPORT_DIR!\NetStatus_Report_!TIMESTAMP!.txt"
set "OUT_CSV=!REPORT_DIR!\NetStatus_Report_!TIMESTAMP!.csv"
set "TEMP_RAW=%TEMP%\netstat_raw_!TIMESTAMP!.tmp"

echo.
echo [*] 开始生成网络状态报表 [!MODE_DESC!] ...
echo [*] 输出目标目录: !REPORT_DIR!

REM 执行 netstat 抓取与解析导出（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
set "EXIT_CODE=0"

REM 1. 抓取原始网络连接状态 (netstat -ano)
echo [*] 正在抓取系统网络连接状态 (netstat -ano) ...
netstat -ano > "!TEMP_RAW!"

REM 检查原始网络数据是否抓取成功
if not exist "!TEMP_RAW!" (
    echo [错误] 无法获取网络状态数据。
    pause
    endlocal
    exit /b 1
)

REM 2. 生成原始文本镜像 (TXT 格式)
echo [*] 正在导出文本镜像报表 (TXT) ...
if "!TRIM_MODE!"=="1" (
    copy /y "!TEMP_RAW!" "!OUT_TXT!" >nul 2>&1
) else (
    (
        echo ======================================================
        echo 网络连接状态镜像报表 [!MODE_DESC!]
        echo 生成时间: %date% %time%
        echo ======================================================
        echo.
        echo   Proto  Local Address          Foreign Address        State           PID
        findstr /i "!FILTER_KEYWORD!" "!TEMP_RAW!"
    ) > "!OUT_TXT!"
)

REM 3. 逐行解析提取字段并导出结构化报表 (CSV 格式)
echo [*] 正在解析网络连接字段并导出数据报表 (CSV) ...

REM 写入 CSV 表头（标准逗号分隔字段）
echo "协议","本地地址","外部地址","状态","PID"> "!OUT_CSV!"

set "CONN_COUNT=0"

REM 确定解析数据源：全量或根据关键字预筛选
set "PARSE_SRC=!TEMP_RAW!"
if "!TRIM_MODE!" neq "1" (
    set "PARSE_SRC=%TEMP%\netstat_filter_!TIMESTAMP!.tmp"
    findstr /i "!FILTER_KEYWORD!" "!TEMP_RAW!" > "!PARSE_SRC!" 2>nul
)

REM 使用 for /f 逐行解析 netstat 输出并提取协议、本地地址、外部地址、状态、PID
for /f "usebackq tokens=1-5" %%a in ("!PARSE_SRC!") do (
    set "PROTO=%%a"
    set "LOCAL_ADDR=%%b"
    set "FOREIGN_ADDR=%%c"
    
    if /i "!PROTO!"=="TCP" (
        set "STATE=%%d"
        set "PID=%%e"
        echo "!PROTO!","!LOCAL_ADDR!","!FOREIGN_ADDR!","!STATE!","!PID!">> "!OUT_CSV!"
        set /a CONN_COUNT+=1
    ) else if /i "!PROTO!"=="UDP" (
        set "STATE=*"
        set "PID=%%d"
        echo "!PROTO!","!LOCAL_ADDR!","!FOREIGN_ADDR!","!STATE!","!PID!">> "!OUT_CSV!"
        set /a CONN_COUNT+=1
    )
)

REM 清理临时中转文件
if exist "!TEMP_RAW!" del /f /q "!TEMP_RAW!" >nul 2>&1
if "!TRIM_MODE!" neq "1" (
    if exist "!PARSE_SRC!" del /f /q "!PARSE_SRC!" >nul 2>&1
)

REM 严格校验报表文件是否成功创建且非空
set "ERR_TXT=0"
set "ERR_CSV=0"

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
    echo [成功] 网络状态报表已成功导出！
    echo   - 文本报表文件: !OUT_TXT!
    echo   - 数据报表文件: !OUT_CSV!
    echo [统计] 当前共捕获并记录了 !CONN_COUNT! 条网络连接记录。
    echo.
    
    REM 提示用户是否需要即时预览导出的网络状态
    set "VIEW_NOW="
    set /p "VIEW_NOW=是否在当前控制台预览网络状态报表？(Y/N, 默认 N): "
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
    echo [失败] 网络状态导出异常！
    if !ERR_TXT! neq 0 (
        echo   [错误] TXT 文本报表导出失败或内容为空。
        if exist "!OUT_TXT!" del /f /q "!OUT_TXT!" >nul 2>&1
    )
    if !ERR_CSV! neq 0 (
        echo   [错误] CSV 数据文件导出失败或内容为空。
        if exist "!OUT_CSV!" del /f /q "!OUT_CSV!" >nul 2>&1
    )
    echo   [提示] 请检查是否具备管理员权限或系统网络服务状态。
)

pause
endlocal
exit /b %EXIT_CODE%
