@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo       模块 11：防火墙动态封禁与高危端口管控 (netsh)
echo ======================================================
echo.

REM 若全局配置未加载且本地存在 config.bat，则引入以获取 SSH 管理端口等参数
if not defined REMOTE_PORT (
    if exist "%~dp0..\config.bat" call "%~dp0..\config.bat" >nul 2>&1
)

REM 检查管理员权限（添加、删除防火墙规则及修改防火墙状态需管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，添加或删除防火墙规则可能需要管理员权限。
    echo [提示] 若规则配置失败，请右键选择“以管理员身份运行”。
    echo.
)

REM 提示功能作用与通信安全防护原理
echo 本模块基于 Windows 高级安全防火墙实现动态应急阻断与端口加固：
echo   - 支持一键封禁可疑外联 IP 地址（入站 / 出站 / 双向阻断）
echo   - 支持一键封禁 445、135-139、3389 等勒索病毒与远程高危端口
echo   - 支持实时检索、精准解除与清理工具包创建的 SecGuard 防护规则
echo.

REM 显示操作选项并接收用户选择
echo 请选择要执行的操作：
echo   [1] 封禁指定可疑 IP 地址 (默认)
echo   [2] 封禁高危端口或自定义端口 (445/135-139/3389)
echo   [3] 查看当前防火墙状态与封禁规则 (show rule)
echo   [4] 解除/删除防火墙封禁规则 (delete rule)
echo   [5] 检测并开启 Windows 防火墙全局防护
echo   [0] 取消操作并返回
echo.

set "OP_MODE="
set /p "OP_MODE=请输入选项编号 (0-5, 默认 1): "
if not defined OP_MODE set "OP_MODE=1"

REM 校验去除空格后的选项
set "TRIM_MODE=!OP_MODE: =!"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

REM 校验是否取消操作
if "!TRIM_MODE!"=="0" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

if "!TRIM_MODE!"=="1" goto :OP_BLOCK_IP
if "!TRIM_MODE!"=="2" goto :OP_BLOCK_PORT
if "!TRIM_MODE!"=="3" goto :OP_VIEW
if "!TRIM_MODE!"=="4" goto :OP_DELETE
if "!TRIM_MODE!"=="5" goto :OP_STATUS

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:OP_BLOCK_IP
echo.
echo ===================== 封禁指定可疑 IP 地址 =====================
echo.

set "TARGET_IP="
set /p "TARGET_IP=请输入要封禁的可疑 IP 地址 (如 192.168.1.100 或 10.0.0.5/24): "
if not defined TARGET_IP (
    echo.
    echo [错误] 目标 IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空
set "TRIM_IP=!TARGET_IP: =!"
if not defined TRIM_IP (
    echo.
    echo [错误] 目标 IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验是否包含双引号，防止破坏后续命令行引号边界
echo(!TRIM_IP!| findstr /c:"\"" >nul 2>&1
if !errorlevel! equ 0 (
    echo.
    echo [错误] 目标 IP 地址包含非法引号！
    pause
    endlocal
    exit /b 1
)

REM 校验 IP 字符合法性（仅允许数字、十六进制字母、点号、冒号、连字符与 CIDR 斜杠）
set "IP_CHAR_OK=1"
for /f "delims=0123456789abcdefABCDEF.:/-" %%c in ("!TRIM_IP!") do set "IP_CHAR_OK=0"
if "!IP_CHAR_OK!"=="0" (
    echo.
    echo [错误] 目标 IP 地址包含非法字符！
    pause
    endlocal
    exit /b 1
)

REM 校验 IP 地址基本格式（IPv4 需含点号，IPv6 需含冒号）
set "IP_FMT_OK=0"
if not "!TRIM_IP:.=!"=="!TRIM_IP!" set "IP_FMT_OK=1"
if not "!TRIM_IP::=!"=="!TRIM_IP!" set "IP_FMT_OK=1"
if "!IP_FMT_OK!"=="0" (
    echo.
    echo [错误] IP 地址格式不合法，请输入有效的 IPv4/IPv6 地址或网段！
    pause
    endlocal
    exit /b 1
)

REM 校验危险特殊地址（禁止封禁 0.0.0.0，对本地回环地址进行二次确认）
if "!TRIM_IP!"=="0.0.0.0" (
    echo.
    echo [错误] 不允许封禁通配地址 0.0.0.0！
    pause
    endlocal
    exit /b 1
)

if "!TRIM_IP!"=="127.0.0.1" goto :CONFIRM_LOOPBACK_IP
if "!TRIM_IP!"=="::1" goto :CONFIRM_LOOPBACK_IP
goto :SELECT_IP_DIR

:CONFIRM_LOOPBACK_IP
echo.
echo [警告] 目标 IP [!TRIM_IP!] 为本地回环地址，封禁后可能导致本地服务通信异常！
set "CONFIRM_LB="
set /p "CONFIRM_LB=是否确认继续封禁本地回环地址？(Y/N, 默认 N): "
if not defined CONFIRM_LB set "CONFIRM_LB=N"
set "TRIM_LB=!CONFIRM_LB: =!"
if /i not "!TRIM_LB!"=="Y" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

:SELECT_IP_DIR
echo.
echo 请选择封禁方向：
echo   [1] 双向封禁 (入站 + 出站, 彻底阻断与该 IP 的一切通信) [默认]
echo   [2] 仅封禁入站 (IN, 阻止该 IP 主动连接本机)
echo   [3] 仅封禁出站 (OUT, 阻止本机进程外联该 IP)
echo.

set "DIR_CHOICE="
set /p "DIR_CHOICE=请输入选项编号 (1-3, 默认 1): "
if not defined DIR_CHOICE set "DIR_CHOICE=1"

REM 校验去除空格后的方向选项
set "TRIM_DIR=!DIR_CHOICE: =!"
if "%TRIM_DIR%"=="" set "TRIM_DIR=1"

set "DO_IN=0"
set "DO_OUT=0"
if "!TRIM_DIR!"=="1" (
    set "DO_IN=1"
    set "DO_OUT=1"
    set "DIR_DESC=双向 [入站+出站]"
) else if "!TRIM_DIR!"=="2" (
    set "DO_IN=1"
    set "DIR_DESC=仅入站 [IN]"
) else if "!TRIM_DIR!"=="3" (
    set "DO_OUT=1"
    set "DIR_DESC=仅出站 [OUT]"
) else (
    echo.
    echo [错误] 无效的方向选项编号: !TRIM_DIR!
    pause
    endlocal
    exit /b 1
)

REM 将规则名中的斜杠与冒号替换为下划线，确保规则名称清晰规范
set "RULE_IP_TAG=!TRIM_IP:/=_!"
set "RULE_IP_TAG=!RULE_IP_TAG::=_!"
set "RULE_IN=SecGuard_BlockIP_!RULE_IP_TAG!_IN"
set "RULE_OUT=SecGuard_BlockIP_!RULE_IP_TAG!_OUT"

echo.
echo [*] 目标封禁 IP: [!TRIM_IP!]
echo [*] 封禁策略方向: !DIR_DESC!
echo [*] 正在向 Windows 防火墙写入阻断规则 ...

REM 执行 netsh advfirewall 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
set "EXIT_CODE=0"
set "ERR_TMP=%TEMP%\fw_ip_err_%random%.tmp"
if exist "!ERR_TMP!" del /f /q "!ERR_TMP!" >nul 2>&1

if "!DO_IN!"=="1" (
    netsh advfirewall firewall delete rule name="!RULE_IN!" >nul 2>&1
    netsh advfirewall firewall add rule name="!RULE_IN!" dir=in action=block remoteip=!TRIM_IP! enable=yes >>"!ERR_TMP!" 2>&1
    if !errorlevel! neq 0 set "EXIT_CODE=1"
)

if "!DO_OUT!"=="1" (
    netsh advfirewall firewall delete rule name="!RULE_OUT!" >nul 2>&1
    netsh advfirewall firewall add rule name="!RULE_OUT!" dir=out action=block remoteip=!TRIM_IP! enable=yes >>"!ERR_TMP!" 2>&1
    if !errorlevel! neq 0 set "EXIT_CODE=1"
)

echo.
if !EXIT_CODE! equ 0 (
    echo [成功] 可疑 IP 防火墙封禁规则已添加并立即生效！
    echo [配置] 封禁目标: !TRIM_IP! [方向: !DIR_DESC!]
    if "!DO_IN!"=="1" echo [规则] !RULE_IN!
    if "!DO_OUT!"=="1" echo [规则] !RULE_OUT!
    echo [说明] 该主机的恶意探测或异常外联通信已被系统底层防火墙阻断。
) else (
    echo [失败] 防火墙封禁规则添加未成功完成。
    if exist "!ERR_TMP!" (
        for %%F in ("!ERR_TMP!") do if %%~zF gtr 0 (
            echo [系统返回信息]
            type "!ERR_TMP!"
        )
    )
    echo [排查建议]
    echo   1. 请确认当前命令窗口是否已通过管理员身份运行；
    echo   2. 请确认输入的 IP 或 CIDR 网段格式正确 [如 192.168.1.100 或 10.0.0.0/24]；
    echo   3. 请确认 Windows Defender Firewall [MpsSvc] 服务处于运行状态。
)
if exist "!ERR_TMP!" del /f /q "!ERR_TMP!" >nul 2>&1
goto :END_SCRIPT

:OP_BLOCK_PORT
echo.
echo ===================== 封禁高危端口或自定义端口 =====================
echo.

echo 请选择端口封禁方案：
echo   [1] 一键封禁勒索病毒与 SMB 高危端口组 (135,137,138,139,445 TCP+UDP 入站) [默认]
echo   [2] 一键封禁远程桌面高危端口 (3389 TCP+UDP 入站)
echo   [3] 自定义封禁指定端口 (支持单端口或多端口, 如 445 或 135,139,445)
echo   [0] 取消操作并返回
echo.

set "PORT_MODE="
set /p "PORT_MODE=请输入选项编号 (0-3, 默认 1): "
if not defined PORT_MODE set "PORT_MODE=1"

REM 校验去除空格后的选项
set "TRIM_PMODE=!PORT_MODE: =!"
if "%TRIM_PMODE%"=="" set "TRIM_PMODE=1"

if "!TRIM_PMODE!"=="0" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

set "TRIM_PORT="
set "PORT_TAG="
set "PROTO_MODE=1"
set "PDIR_MODE=1"

if "!TRIM_PMODE!"=="1" (
    set "TRIM_PORT=135,137,138,139,445"
    set "PORT_TAG=SMB_135_445"
    set "PROTO_MODE=1"
    set "PDIR_MODE=1"
    goto :CONFIRM_PORT_BLOCK
)

if "!TRIM_PMODE!"=="2" (
    set "TRIM_PORT=3389"
    set "PORT_TAG=3389"
    set "PROTO_MODE=1"
    set "PDIR_MODE=1"
    goto :CONFIRM_PORT_BLOCK
)

if "!TRIM_PMODE!"=="3" goto :INPUT_CUSTOM_PORT

echo.
echo [错误] 无效的选项编号: !TRIM_PMODE!
pause
endlocal
exit /b 1

:INPUT_CUSTOM_PORT
echo.
set "RAW_PORT="
set /p "RAW_PORT=请输入要封禁的端口号或端口列表 (如 445 或 135,139,445): "
if not defined RAW_PORT (
    echo.
    echo [错误] 端口号输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空
set "TRIM_PORT=!RAW_PORT: =!"
if "%TRIM_PORT%"=="" (
    echo.
    echo [错误] 端口号输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验端口格式是否仅包含数字、逗号与连字符
set "PORT_VALID=1"
for /f "delims=0123456789,-" %%c in ("!TRIM_PORT!") do set "PORT_VALID=0"
if "!PORT_VALID!"=="0" (
    echo.
    echo [错误] 端口格式不合法，仅支持数字、逗号[,]或端口范围[-]！
    pause
    endlocal
    exit /b 1
)

echo.
echo 请选择要封禁的传输层协议：
echo   [1] TCP + UDP 双协议 (默认)
echo   [2] 仅 TCP 协议
echo   [3] 仅 UDP 协议
echo.
set "RAW_PROTO="
set /p "RAW_PROTO=请输入协议选项 (1-3, 默认 1): "
if not defined RAW_PROTO set "RAW_PROTO=1"
set "PROTO_MODE=!RAW_PROTO: =!"
if "%PROTO_MODE%"=="" set "PROTO_MODE=1"
if not "!PROTO_MODE!"=="1" if not "!PROTO_MODE!"=="2" if not "!PROTO_MODE!"=="3" (
    echo.
    echo [错误] 无效的协议选项: !PROTO_MODE!
    pause
    endlocal
    exit /b 1
)

echo.
echo 请选择端口封禁方向：
echo   [1] 仅封禁入站 (IN, 阻止外部访问本机端口, 默认)
echo   [2] 仅封禁出站 (OUT, 阻止本机访问外部目标端口)
echo   [3] 双向封禁 (入站 + 出站)
echo.
set "RAW_PDIR="
set /p "RAW_PDIR=请输入方向选项 (1-3, 默认 1): "
if not defined RAW_PDIR set "RAW_PDIR=1"
set "PDIR_MODE=!RAW_PDIR: =!"
if "%PDIR_MODE%"=="" set "PDIR_MODE=1"
if not "!PDIR_MODE!"=="1" if not "!PDIR_MODE!"=="2" if not "!PDIR_MODE!"=="3" (
    echo.
    echo [错误] 无效的方向选项: !PDIR_MODE!
    pause
    endlocal
    exit /b 1
)

set "PORT_TAG=!TRIM_PORT:,=_!"

:CONFIRM_PORT_BLOCK
REM 安全保护：若封禁入站端口中包含 SSH 远程运维端口，则弹出二次确认防断连
set "CHECK_SSH=0"
set "SSH_WARN=0"
if "!PDIR_MODE!"=="1" set "CHECK_SSH=1"
if "!PDIR_MODE!"=="3" set "CHECK_SSH=1"
if "!CHECK_SSH!"=="1" (
    set "PADDED_PORTS=,!TRIM_PORT!,"
    if not "!PADDED_PORTS:,22,=!"=="!PADDED_PORTS!" set "SSH_WARN=1"
    if not "!PADDED_PORTS:,2322,=!"=="!PADDED_PORTS!" set "SSH_WARN=1"
    if defined REMOTE_PORT (
        if not "!PADDED_PORTS:,%REMOTE_PORT%,=!"=="!PADDED_PORTS!" set "SSH_WARN=1"
    )
)

if "!SSH_WARN!"=="1" (
    echo.
    echo [警告] 检测到待封禁入站端口中包含 SSH 远程管理端口！
    echo [警告] 在远程运维模式下封禁 SSH 端口可能导致当前管理连接立即中断！
    set "CONFIRM_SSH="
    set /p "CONFIRM_SSH=是否仍确认执行该高风险端口封禁？(Y/N, 默认 N): "
    if not defined CONFIRM_SSH set "CONFIRM_SSH=N"
    set "TRIM_SSH=!CONFIRM_SSH: =!"
    if /i not "!TRIM_SSH!"=="Y" (
        echo.
        echo [*] 操作已取消，已保护当前 SSH 管理通道。
        pause
        endlocal
        exit /b 0
    )
)

echo.
echo [*] 目标管控端口: [!TRIM_PORT!]
echo [*] 正在配置 Windows 防火墙端口阻断规则 ...

REM 执行 netsh advfirewall 端口规则写入（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
set "EXIT_CODE=0"
set "ERR_TMP=%TEMP%\fw_port_err_%random%.tmp"
if exist "!ERR_TMP!" del /f /q "!ERR_TMP!" >nul 2>&1

if "!PDIR_MODE!"=="1" call :APPLY_PORT_PROTO in "!PROTO_MODE!" "!TRIM_PORT!" "!PORT_TAG!"
if "!PDIR_MODE!"=="2" call :APPLY_PORT_PROTO out "!PROTO_MODE!" "!TRIM_PORT!" "!PORT_TAG!"
if "!PDIR_MODE!"=="3" (
    call :APPLY_PORT_PROTO in "!PROTO_MODE!" "!TRIM_PORT!" "!PORT_TAG!"
    call :APPLY_PORT_PROTO out "!PROTO_MODE!" "!TRIM_PORT!" "!PORT_TAG!"
)

echo.
if !EXIT_CODE! equ 0 (
    echo [成功] 高危端口防火墙封禁规则已成功配置并生效！
    echo [配置] 封禁端口: !TRIM_PORT!
    echo [说明] 已在防火墙底层拦截目标端口的非法探测与通信请求。
) else (
    echo [失败] 端口封禁规则添加过程中出现异常。
    if exist "!ERR_TMP!" (
        for %%F in ("!ERR_TMP!") do if %%~zF gtr 0 (
            echo [系统返回信息]
            type "!ERR_TMP!"
        )
    )
    echo [排查建议]
    echo   1. 请确认当前是否已通过管理员身份运行；
    echo   2. 请检查端口范围格式是否有效 [端口取值范围 1-65535]。
)
if exist "!ERR_TMP!" del /f /q "!ERR_TMP!" >nul 2>&1
goto :END_SCRIPT

:APPLY_PORT_PROTO
REM 子程序：按协议模式分发端口规则写入（%1=方向, %2=协议模式, %3=端口列表, %4=规则标签）
if "%~2"=="1" (
    call :ADD_PORT_RULE TCP "%~1" "%~3" "SecGuard_BlockPort_%~4_TCP_%~1"
    call :ADD_PORT_RULE UDP "%~1" "%~3" "SecGuard_BlockPort_%~4_UDP_%~1"
) else if "%~2"=="2" (
    call :ADD_PORT_RULE TCP "%~1" "%~3" "SecGuard_BlockPort_%~4_TCP_%~1"
) else if "%~2"=="3" (
    call :ADD_PORT_RULE UDP "%~1" "%~3" "SecGuard_BlockPort_%~4_UDP_%~1"
)
exit /b 0

:ADD_PORT_RULE
REM 子程序：写入单条防火墙端口拦截规则（%1=协议, %2=方向, %3=端口列表, %4=规则名称）
if /i "%~2"=="in" (
    set "PORT_ARG=localport=%~3"
) else (
    set "PORT_ARG=remoteport=%~3"
)
netsh advfirewall firewall delete rule name="%~4" >nul 2>&1
netsh advfirewall firewall add rule name="%~4" dir=%~2 action=block protocol=%~1 !PORT_ARG! enable=yes >>"!ERR_TMP!" 2>&1
if !errorlevel! equ 0 (
    echo [成功] 已生效规则: %~4 [协议: %~1, 方向: %~2]
) else (
    set "EXIT_CODE=1"
    echo [失败] 规则写入失败: %~4
)
exit /b 0

:OP_VIEW
echo.
echo ===================== 查看防火墙状态与封禁规则 =====================
echo.
echo [*] 当前 Windows 防火墙各网络配置文件状态：
echo ------------------------------------------------------
netsh advfirewall show allprofiles state
echo ------------------------------------------------------
echo.
echo 请选择规则检索方式：
echo   [1] 仅查看本工具包创建的防护规则 (SecGuard_ 前缀) [默认]
echo   [2] 按规则名称关键词筛选系统防火墙规则
echo.

set "VIEW_MODE="
set /p "VIEW_MODE=请输入选项编号 (1-2, 默认 1): "
if not defined VIEW_MODE set "VIEW_MODE=1"
set "TRIM_VMODE=!VIEW_MODE: =!"
if "%TRIM_VMODE%"=="" set "TRIM_VMODE=1"

set "SEARCH_KEY=SecGuard_"
if "!TRIM_VMODE!"=="1" goto :START_VIEW_SCAN
if "!TRIM_VMODE!"=="2" goto :VIEW_INPUT_KW

echo [错误] 无效的选项编号: !TRIM_VMODE!
pause
endlocal
exit /b 1

:VIEW_INPUT_KW
set "RAW_KW="
set /p "RAW_KW=请输入要筛选的规则名称关键词: "
if not defined RAW_KW (
    echo [错误] 检索关键词不能为空！
    pause
    endlocal
    exit /b 1
)
set "CHECK_KW=!RAW_KW: =!"
if "!CHECK_KW!"=="" (
    echo [错误] 检索关键词不能为空！
    pause
    endlocal
    exit /b 1
)
for /f "tokens=* delims= " %%k in ("!RAW_KW!") do set "SEARCH_KEY=%%k"
echo(!SEARCH_KEY!| find "=" >nul 2>&1
if !errorlevel! equ 0 (
    echo [错误] 检索关键词不能包含等号 [=]！
    pause
    endlocal
    exit /b 1
)
if "!SEARCH_KEY:~0,1!"=="*" (
    echo [错误] 检索关键词不能以星号 [*] 开头！
    pause
    endlocal
    exit /b 1
)

:START_VIEW_SCAN

echo.
echo [*] 正在检索匹配 [!SEARCH_KEY!] 的防火墙规则 ...
echo ------------------------------------------------------

REM 执行 netsh show rule 命令并按规则块解析输出（姿势 B 规范：脚本内仅执行本地逻辑）
set "RULE_TMP=%TEMP%\fw_rules_%random%.tmp"
netsh advfirewall firewall show rule name=all > "!RULE_TMP!" 2>&1
set "NETSH_RET=!errorlevel!"

if !NETSH_RET! neq 0 (
    echo [失败] 无法读取防火墙规则列表，错误码: !NETSH_RET!
    if exist "!RULE_TMP!" (
        type "!RULE_TMP!"
        del /f /q "!RULE_TMP!" >nul 2>&1
    )
    set "EXIT_CODE=!NETSH_RET!"
    goto :END_SCRIPT
)

call :FILTER_RULES "!SEARCH_KEY!"
if exist "!RULE_TMP!" del /f /q "!RULE_TMP!" >nul 2>&1

echo.
echo ------------------------------------------------------
if !MATCH_COUNT! equ 0 (
    echo [提示] 未检索到名称包含 [!SEARCH_KEY!] 的防火墙规则。
) else (
    echo [成功] 共检索到 !MATCH_COUNT! 条匹配的防火墙规则。
)
set "EXIT_CODE=0"
goto :END_SCRIPT

:FILTER_RULES
REM 子程序：逐块筛选防火墙规则输出，避免重复派生外部 findstr 进程
set "IN_MATCH=0"
set "MATCH_COUNT=0"
for /f "usebackq delims=" %%L in ("!RULE_TMP!") do (
    set "LINE_TXT=%%L"
    set "IS_HDR=0"
    if "!LINE_TXT:规则名称:=!" neq "!LINE_TXT!" set "IS_HDR=1"
    if "!LINE_TXT:Rule Name:=!" neq "!LINE_TXT!" set "IS_HDR=1"

    if "!IS_HDR!"=="1" (
        set "IN_MATCH=0"
        if /i "!LINE_TXT:%~1=!" neq "!LINE_TXT!" (
            set "IN_MATCH=1"
            set /a MATCH_COUNT+=1
            echo.
            echo [规则 #!MATCH_COUNT!]
            echo(!LINE_TXT!
        )
    ) else (
        if "!IN_MATCH!"=="1" echo(!LINE_TXT!
    )
)
exit /b 0

:OP_DELETE
echo.
echo ===================== 解除/删除防火墙封禁规则 =====================
echo.
echo 请选择删除方式：
echo   [1] 按 IP 地址解除封禁 (移除 SecGuard_BlockIP_ 规则) [默认]
echo   [2] 按精确规则名称删除指定规则
echo   [3] 一键清理所有本工具包创建的防护规则 (SecGuard_*)
echo   [0] 取消操作并返回
echo.

set "DEL_MODE="
set /p "DEL_MODE=请输入选项编号 (0-3, 默认 1): "
if not defined DEL_MODE set "DEL_MODE=1"
set "TRIM_DMODE=!DEL_MODE: =!"
if "%TRIM_DMODE%"=="" set "TRIM_DMODE=1"

if "!TRIM_DMODE!"=="0" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

if "!TRIM_DMODE!"=="1" goto :DEL_BY_IP
if "!TRIM_DMODE!"=="2" goto :DEL_BY_NAME
if "!TRIM_DMODE!"=="3" goto :DEL_ALL_SECGUARD

echo.
echo [错误] 无效的选项编号: !TRIM_DMODE!
pause
endlocal
exit /b 1

:DEL_BY_IP
echo.
set "UNBLOCK_IP="
set /p "UNBLOCK_IP=请输入要解除封禁的 IP 地址 (如 192.168.1.100): "
if not defined UNBLOCK_IP (
    echo [错误] IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空
set "TRIM_IP=!UNBLOCK_IP: =!"
if "%TRIM_IP%"=="" (
    echo [错误] IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

set "RULE_IP_TAG=!TRIM_IP:/=_!"
set "RULE_IP_TAG=!RULE_IP_TAG::=_!"
set "DEL_COUNT=0"

echo.
echo [*] 正在解除 IP [!TRIM_IP!] 的防火墙封禁规则 ...

for %%R in ("SecGuard_BlockIP_!RULE_IP_TAG!_IN" "SecGuard_BlockIP_!RULE_IP_TAG!_OUT" "SecGuard_BlockIP_!RULE_IP_TAG!") do (
    netsh advfirewall firewall delete rule name=%%R >nul 2>&1
    if !errorlevel! equ 0 (
        set /a DEL_COUNT+=1
        echo [成功] 已移除规则: %%~R
    )
)

echo.
if !DEL_COUNT! gtr 0 (
    echo [成功] 已解除 IP [!TRIM_IP!] 的封禁，共移除 !DEL_COUNT! 条规则。
    set "EXIT_CODE=0"
) else (
    echo [提示] 未找到与 IP [!TRIM_IP!] 对应的 SecGuard_BlockIP 封禁规则。
    echo [提示] 请确认 IP 地址是否正确，或使用选项 [3] 查看精确规则名称后按名称删除。
    set "EXIT_CODE=1"
)
goto :END_SCRIPT

:DEL_BY_NAME
echo.
set "RAW_RNAME="
set /p "RAW_RNAME=请输入要删除的精确规则名称 (如 SecGuard_BlockPort_3389_TCP_in): "
if not defined RAW_RNAME (
    echo [错误] 规则名称不能为空！
    pause
    endlocal
    exit /b 1
)

set "CHECK_RNAME=!RAW_RNAME: =!"
if "%CHECK_RNAME%"=="" (
    echo [错误] 规则名称不能为空！
    pause
    endlocal
    exit /b 1
)

for /f "tokens=* delims= " %%n in ("!RAW_RNAME!") do set "TRIM_RNAME=%%n"

echo.
echo [*] 正在删除防火墙规则 [!TRIM_RNAME!] ...
set "ERR_TMP=%TEMP%\fw_del_err_%random%.tmp"
netsh advfirewall firewall delete rule name="!TRIM_RNAME!" >"!ERR_TMP!" 2>&1
set "EXIT_CODE=!errorlevel!"

echo.
if !EXIT_CODE! equ 0 (
    echo [成功] 防火墙规则 [!TRIM_RNAME!] 已成功删除。
) else (
    echo [失败] 删除规则未成功完成，错误码: !EXIT_CODE!
    if exist "!ERR_TMP!" (
        for %%F in ("!ERR_TMP!") do if %%~zF gtr 0 (
            echo [系统返回信息]
            type "!ERR_TMP!"
        )
    )
)
if exist "!ERR_TMP!" del /f /q "!ERR_TMP!" >nul 2>&1
goto :END_SCRIPT

:DEL_ALL_SECGUARD
echo.
echo [警告] 此操作将移除所有由本工具包创建的 SecGuard_* 防火墙拦截规则！
set "CONFIRM_ALL="
set /p "CONFIRM_ALL=是否确认清空全部 SecGuard_* 防护规则？(Y/N, 默认 N): "
if not defined CONFIRM_ALL set "CONFIRM_ALL=N"
set "TRIM_CALL=!CONFIRM_ALL: =!"
if /i not "!TRIM_CALL!"=="Y" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

echo.
echo [*] 正在扫描并清理所有 SecGuard_* 防护规则 ...

set "RULE_TMP=%TEMP%\fw_clean_%random%.tmp"
netsh advfirewall firewall show rule name=all > "!RULE_TMP!" 2>&1
if !errorlevel! neq 0 (
    echo [失败] 无法读取当前防火墙规则列表，请确认管理员权限。
    if exist "!RULE_TMP!" del /f /q "!RULE_TMP!" >nul 2>&1
    set "EXIT_CODE=1"
    goto :END_SCRIPT
)

set "DEL_COUNT=0"
for /f "usebackq delims=" %%L in ("!RULE_TMP!") do (
    set "LINE_TXT=%%L"
    set "IS_HDR=0"
    if "!LINE_TXT:规则名称:=!" neq "!LINE_TXT!" set "IS_HDR=1"
    if "!LINE_TXT:Rule Name:=!" neq "!LINE_TXT!" set "IS_HDR=1"

    if "!IS_HDR!"=="1" (
        if /i "!LINE_TXT:SecGuard_=!" neq "!LINE_TXT!" (
            for /f "tokens=1,* delims=:" %%a in ("!LINE_TXT!") do (
                for /f "tokens=* delims= " %%r in ("%%b") do (
                    netsh advfirewall firewall delete rule name="%%r" >nul 2>&1
                    if !errorlevel! equ 0 (
                        set /a DEL_COUNT+=1
                        echo [成功] 已清理规则: %%r
                    )
                )
            )
        )
    )
)
if exist "!RULE_TMP!" del /f /q "!RULE_TMP!" >nul 2>&1

echo.
if !DEL_COUNT! gtr 0 (
    echo [成功] 共清理 !DEL_COUNT! 条 SecGuard_* 防火墙规则。
) else (
    echo [提示] 当前系统中未检测到任何 SecGuard_* 防火墙规则。
)
set "EXIT_CODE=0"
goto :END_SCRIPT

:OP_STATUS
echo.
echo ===================== 检测并开启 Windows 防火墙 =====================
echo.
echo [*] 当前 Windows 防火墙配置状态：
echo ------------------------------------------------------
netsh advfirewall show allprofiles state
set "EXIT_CODE=!errorlevel!"
echo ------------------------------------------------------
echo.

if !EXIT_CODE! neq 0 (
    echo [失败] 无法查询防火墙状态，请确认 Windows Defender Firewall 服务是否正常运行。
    goto :END_SCRIPT
)

set "ENABLE_FW="
set /p "ENABLE_FW=是否立即开启全部配置文件的防火墙 (allprofiles state on)？(Y/N, 默认 N): "
if not defined ENABLE_FW set "ENABLE_FW=N"
set "TRIM_EN=!ENABLE_FW: =!"
if /i not "!TRIM_EN!"=="Y" (
    echo.
    echo [*] 已保持当前防火墙开关状态不变。
    goto :END_SCRIPT
)

echo.
echo [*] 正在开启域、专用、公用全部配置文件的 Windows 防火墙 ...
netsh advfirewall set allprofiles state on
set "EXIT_CODE=!errorlevel!"
echo.
if !EXIT_CODE! equ 0 (
    echo [成功] Windows 防火墙已全部开启并处于防护状态。
    echo.
    netsh advfirewall show allprofiles state
) else (
    echo [失败] 开启防火墙失败，错误码: !EXIT_CODE!
    echo [提示] 修改全局防火墙状态需要管理员权限。
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal & exit /b %EXIT_CODE%
