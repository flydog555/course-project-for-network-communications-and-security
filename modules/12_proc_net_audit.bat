@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 12：进程-网络连接 PID 关联审计 (12_proc_net_audit.bat)
REM  所属分类：网络通信与安全防御（拓展安全模块）
REM  设计思路与安全闭环：
REM    1. 平时单看 netstat -ano 只能看到 PID，单看 tasklist 看不到外部通信 IP；
REM    2. 本模块先同时抓取 netstat -ano 和 tasklist /fo csv /nh 两个快照；
REM    3. 利用批处理的动态变量名技巧（PN_IMG_<PID> 和 PN_SESS_<PID>）在内存中构建一张
REM       类似“哈希表/字典”的 PID 映射索引，再把每条网络连接通过 PID 匹配出真实进程名；
REM    4. 导出格式化的 TXT 审计台账和 CSV 数据表；若发现可疑外联进程，可直接配合
REM       模块 01（终止进程）和模块 11（防火墙封禁 IP）完成安全应急处置闭环。
REM ==============================================================================

echo ======================================================
echo       模块 12：进程-网络连接 PID 关联审计 (netstat+tasklist)
echo ======================================================
echo.

REM 检查管理员权限（管理员身份可获取更完整的系统服务进程名称）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，部分系统级进程或连接详细信息可能受限。
    echo.
)

echo 本模块联立网络连接 (netstat -ano) 与进程列表 (tasklist) 进行 PID 关联审计：
echo   - 定位外联 IP、监听端口对应的真实所属进程名与会话类型
echo   - 导出结构化报表 (.csv) 与易读审计台账 (.txt)，便于与模块 01 形成应急闭环
echo.

echo 请选择进程-网络连接关联审计模式：
echo   [1] 全量关联审计模式 (全部 TCP + UDP 网络连接关联进程) [默认]
echo   [2] 外联活动会话审计模式 (仅审计 ESTABLISHED 已建立的外联连接)
echo   [3] 监听端口进程审计模式 (仅审计 LISTENING 正在监听的端口及所属进程)
echo   [4] 自定义关键词筛选审计 (支持按进程名 / PID / IP / 端口过滤)
echo   [0] 取消操作并返回
echo.

set "AUDIT_MODE="
set /p "AUDIT_MODE=请输入选项编号 (0-4, 默认 1): "
if not defined AUDIT_MODE set "AUDIT_MODE=1"

set "TRIM_MODE=%AUDIT_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

if "!TRIM_MODE!"=="0" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

set "FILTER_KEYWORD="
if "!TRIM_MODE!"=="1" (
    set "MODE_DESC=全量关联审计模式 (全部连接)"
    goto :START_AUDIT
)
if "!TRIM_MODE!"=="2" (
    set "MODE_DESC=外联活动会话审计模式 [ESTABLISHED]"
    goto :START_AUDIT
)
if "!TRIM_MODE!"=="3" (
    set "MODE_DESC=监听端口进程审计模式 [LISTENING]"
    goto :START_AUDIT
)
if "!TRIM_MODE!"=="4" (
    goto :PROMPT_FILTER
)

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:PROMPT_FILTER
set "FILTER_INPUT="
set /p "FILTER_INPUT=请输入筛选关键词 (如 chrome.exe、443、192.168 或 PID): "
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

:START_AUDIT

REM 生成标准时间戳 (YYYYMMDD_HHMMSS)：优先 PowerShell，依次兜底 WMIC 和纯批处理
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

REM 确定报表输出目录并规整为绝对路径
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

set "OUT_TXT=!REPORT_DIR!\ProcNetAudit_Report_!TIMESTAMP!.txt"
set "OUT_CSV=!REPORT_DIR!\ProcNetAudit_Report_!TIMESTAMP!.csv"
set "TEMP_NET=%TEMP%\audit_net_!TIMESTAMP!_%random%.tmp"
set "TEMP_TASK=%TEMP%\audit_task_!TIMESTAMP!_%random%.tmp"
set "TEMP_JOIN=%TEMP%\audit_join_!TIMESTAMP!_%random%.tmp"
set "TEMP_FILT=%TEMP%\audit_filt_!TIMESTAMP!_%random%.tmp"

echo.
echo [*] 开始执行进程-网络连接关联审计 [!MODE_DESC!] ...
echo [*] 输出目标目录: !REPORT_DIR!

set "EXIT_CODE=0"

REM 第一步：同时采集网络连接快照与进程 CSV 快照（/nh 表示不输出表头）
echo [*] 正在采集系统网络连接状态 (netstat -ano) ...
netstat -ano > "!TEMP_NET!" 2>nul

echo [*] 正在采集当前运行进程列表 (tasklist /fo csv /nh) ...
tasklist /fo csv /nh > "!TEMP_TASK!" 2>nul

REM 校验两个快照文件是否都成功生成且非空
set "SNAP_OK=1"
if not exist "!TEMP_NET!" (
    set "SNAP_OK=0"
) else (
    for %%F in ("!TEMP_NET!") do if %%~zF equ 0 set "SNAP_OK=0"
)
if not exist "!TEMP_TASK!" (
    set "SNAP_OK=0"
) else (
    for %%F in ("!TEMP_TASK!") do if %%~zF equ 0 set "SNAP_OK=0"
)

if "!SNAP_OK!"=="0" (
    echo [错误] 无法获取完整的网络连接或进程快照数据。
    if exist "!TEMP_NET!" del /f /q "!TEMP_NET!" >nul 2>&1
    if exist "!TEMP_TASK!" del /f /q "!TEMP_TASK!" >nul 2>&1
    pause
    endlocal
    exit /b 1
)

REM 第二步：在内存中建立 PID -> 进程名 / 会话名 的键值映射索引
REM 说明：%%~a 中的 ~ 会自动剥掉 CSV 字段两侧的双引号；把变量命名为 PN_IMG_PID 即可按 PID 常数时间查表
echo [*] 正在构建进程 PID 映射索引 ...
set "PROC_TOTAL=0"
for /f "usebackq tokens=1-3 delims=," %%a in ("!TEMP_TASK!") do (
    set "T_IMG=%%~a"
    set "T_PID=%%~b"
    set "T_SESS=%%~c"
    if defined T_PID (
        if /i not "!T_PID!"=="PID" (
            if not defined T_SESS set "T_SESS=-"
            set "PN_IMG_!T_PID!=!T_IMG!"
            set "PN_SESS_!T_PID!=!T_SESS!"
            set /a PROC_TOTAL+=1
        )
    )
)

REM 第三步：逐行解析 netstat 输出，区分 TCP(5列) 和 UDP(4列)，再按 PID 查表关联进程名
echo [*] 正在执行网络连接与进程 PID 关联匹配 ...
type nul > "!TEMP_JOIN!"
for /f "usebackq tokens=1-5" %%a in ("!TEMP_NET!") do (
    set "PROTO=%%a"
    set "LOCAL_ADDR=%%b"
    set "FOREIGN_ADDR=%%c"
    set "STATE="
    set "PID="

    if /i "!PROTO!"=="TCP" (
        set "STATE=%%d"
        set "PID=%%e"
    ) else if /i "!PROTO!"=="UDP" (
        set "STATE=*"
        set "PID=%%d"
    )

    if defined PID (
        set "MATCH_OK=1"
        if "!TRIM_MODE!"=="2" (
            if /i not "!STATE!"=="ESTABLISHED" set "MATCH_OK=0"
        ) else if "!TRIM_MODE!"=="3" (
            if /i not "!STATE!"=="LISTENING" set "MATCH_OK=0"
        )

        if "!MATCH_OK!"=="1" (
            set "P_NAME=[未知/已退出]"
            set "P_SESS=-"
            REM 批处理中不能直接写 !PN_IMG_!PID!! 这种双层感叹号嵌套，所以用内层 for 变量 %%p 过渡一次就能正确取值
            for /f "delims=" %%p in ("!PID!") do (
                if defined PN_IMG_%%~p (
                    set "P_NAME=!PN_IMG_%%~p!"
                    set "P_SESS=!PN_SESS_%%~p!"
                )
            )
            >> "!TEMP_JOIN!" echo "!PROTO!","!LOCAL_ADDR!","!FOREIGN_ADDR!","!STATE!","!PID!","!P_NAME!","!P_SESS!"
        )
    )
)

REM 第四步：若是自定义关键词模式，在已经关联好进程名的记录上做精确字面量过滤 (/l)
REM 这样做的好处是无论是按进程名（如 chrome.exe）、IP 还是端口搜索都能同时命中
set "FINAL_SRC=!TEMP_JOIN!"
if "!TRIM_MODE!"=="4" (
    findstr /i /l /c:"!FILTER_KEYWORD!" "!TEMP_JOIN!" > "!TEMP_FILT!" 2>nul
    set "FINAL_SRC=!TEMP_FILT!"
)

REM 第五步：将关联结果同步导出为 CSV 数据表和列对齐的 TXT 审计台账
echo [*] 正在导出关联审计报表 (TXT / CSV) ...
echo "协议","本地地址","外部地址","状态","PID","所属进程名","会话名"> "!OUT_CSV!"

(
    echo ============================================================================================================
    echo 进程-网络连接 PID 关联审计报表 [!MODE_DESC!]
    echo 生成时间: %date% %time%
    echo ============================================================================================================
    echo.
    echo 协议   状态           PID      所属进程名                 本地地址                 外部地址
    echo ------ -------------- -------- -------------------------- ------------------------ ------------------------
) > "!OUT_TXT!"

set "CONN_COUNT=0"
set "ESTAB_COUNT=0"
set "LISTEN_COUNT=0"
set "UNKNOWN_COUNT=0"

if exist "!FINAL_SRC!" (
    for /f "usebackq tokens=1-7 delims=," %%a in ("!FINAL_SRC!") do (
        set "R_PROTO=%%~a"
        set "R_LOCAL=%%~b"
        set "R_FOREIGN=%%~c"
        set "R_STATE=%%~d"
        set "R_PID=%%~e"
        set "R_PROC=%%~f"
        set "R_SESS=%%~g"

        >> "!OUT_CSV!" echo "!R_PROTO!","!R_LOCAL!","!R_FOREIGN!","!R_STATE!","!R_PID!","!R_PROC!","!R_SESS!"

        REM 文本台账列宽对齐技巧：先在字符串末尾拼接足够空格再截取固定长度；
        REM 如果进程名超过 25 个字符或本地地址为较长的 IPv6 地址，则保留完整字符串不截断，防止丢失审计线索
        set "C_PROTO=!R_PROTO!      "
        set "C_PROTO=!C_PROTO:~0,6!"
        set "C_STATE=!R_STATE!              "
        set "C_STATE=!C_STATE:~0,14!"
        set "C_PID=!R_PID!        "
        set "C_PID=!C_PID:~0,8!"

        if "!R_PROC:~25,1!"=="" (
            set "C_PROC=!R_PROC!                          "
            set "C_PROC=!C_PROC:~0,26!"
        ) else (
            set "C_PROC=!R_PROC! "
        )

        if "!R_LOCAL:~23,1!"=="" (
            set "C_LOCAL=!R_LOCAL!                        "
            set "C_LOCAL=!C_LOCAL:~0,24!"
        ) else (
            set "C_LOCAL=!R_LOCAL! "
        )

        >> "!OUT_TXT!" echo !C_PROTO! !C_STATE! !C_PID! !C_PROC! !C_LOCAL! !R_FOREIGN!

        REM 累计各类连接状态统计指标
        set /a CONN_COUNT+=1
        if /i "!R_STATE!"=="ESTABLISHED" set /a ESTAB_COUNT+=1
        if /i "!R_STATE!"=="LISTENING" set /a LISTEN_COUNT+=1
        if "!R_PROC!"=="[未知/已退出]" set /a UNKNOWN_COUNT+=1
    )
)

REM 在 TXT 台账末尾追加审计统计汇总与应急处置建议
(
    echo.
    echo ============================================================================================================
    echo [审计统计] 关联连接总数: !CONN_COUNT! ^| 外联活动会话^(ESTABLISHED^): !ESTAB_COUNT! ^| 监听端口^(LISTENING^): !LISTEN_COUNT! ^| 未匹配进程: !UNKNOWN_COUNT!
    echo [应急提示] 如发现可疑外联或恶意监听，请记录目标 PID 或进程名，使用模块 01 ^(终止进程^) 进行应急阻断。
    echo ============================================================================================================
) >> "!OUT_TXT!"

REM 清理所有临时中转文件
if exist "!TEMP_NET!" del /f /q "!TEMP_NET!" >nul 2>&1
if exist "!TEMP_TASK!" del /f /q "!TEMP_TASK!" >nul 2>&1
if exist "!TEMP_JOIN!" del /f /q "!TEMP_JOIN!" >nul 2>&1
if exist "!TEMP_FILT!" del /f /q "!TEMP_FILT!" >nul 2>&1

REM 校验导出的两个报表文件是否都生成成功且非空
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
    echo [成功] 进程-网络连接关联审计报表已成功导出！
    echo   - 文本台账文件: !OUT_TXT!
    echo   - 数据报表文件: !OUT_CSV!
    echo [统计] 已加载进程索引 !PROC_TOTAL! 条，共关联匹配 !CONN_COUNT! 条网络连接记录。
    echo [统计] 外联活动会话[ESTABLISHED]: !ESTAB_COUNT! 条，监听端口[LISTENING]: !LISTEN_COUNT! 条，已退出/未知进程: !UNKNOWN_COUNT! 条。
    echo [提示] 如发现可疑外联进程，可记录其 PID 或进程名后调用模块 01 执行紧急终止。
    echo.

    set "VIEW_NOW="
    set /p "VIEW_NOW=是否在当前控制台预览关联审计报表？(Y/N, 默认 N): "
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
    echo [失败] 进程-网络连接关联审计导出异常！
    if !ERR_TXT! neq 0 (
        echo   [错误] TXT 审计台账导出失败或内容为空。
        if exist "!OUT_TXT!" del /f /q "!OUT_TXT!" >nul 2>&1
    )
    if !ERR_CSV! neq 0 (
        echo   [错误] CSV 数据文件导出失败或内容为空。
        if exist "!OUT_CSV!" del /f /q "!OUT_CSV!" >nul 2>&1
    )
    echo   [提示] 请检查是否具备管理员权限或系统网络/进程服务状态。
)

pause
endlocal & exit /b %EXIT_CODE%
