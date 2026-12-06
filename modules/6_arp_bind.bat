@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 06：IP-MAC 绑定功能 (ARP 防御)
echo ======================================================
echo.

REM 检查管理员权限（系统核心网络配置与 ARP 静态绑定需管理员权限）
net session >nul 2>&1
if !errorlevel! neq 0 (
    echo [提示] 当前未以管理员权限运行，修改网络 ARP 绑定可能需要管理员权限。
    echo [提示] 若执行添加或删除绑定失败，请右键选择“以管理员身份运行”。
    echo.
)

REM 提示功能作用与通信安全防护原理
echo 本模块用于局域网通信安全加固与 ARP 欺骗防御：
echo   - 静态绑定关键网络节点（如默认网关/核心服务器）的 IP 与 MAC 映射
echo   - 防范局域网 ARP 欺骗（ARP Spoofing）、中间人攻击与流量劫持
echo   - 支持通过 netsh interface ipv4 及 arp -s 命令进行双重容错绑定
echo.

REM 显示操作选项并接收用户选择
echo 请选择要执行的操作：
echo   [1] 手动添加/设置静态 IP-MAC 绑定 (默认)
echo   [2] 查看当前 ARP 映射表与绑定状态 (arp -a)
echo   [3] 删除/解除静态 IP-MAC 绑定 (恢复动态学习)
echo   [4] 快速自动检测并绑定当前默认网关 (一键防网关欺骗)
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

if "!TRIM_MODE!"=="1" goto :OP_BIND
if "!TRIM_MODE!"=="2" goto :OP_VIEW
if "!TRIM_MODE!"=="3" goto :OP_DELETE
if "!TRIM_MODE!"=="4" goto :OP_AUTO_GATEWAY

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:OP_BIND
echo.
echo ===================== 添加/设置静态 IP-MAC 绑定 =====================
echo.

set "TARGET_IP="
set /p "TARGET_IP=请输入要绑定的目标 IP 地址 (如 192.168.1.1): "
if not defined TARGET_IP (
    echo.
    echo [错误] 目标 IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空
set "TRIM_IP=%TARGET_IP: =%"
if "%TRIM_IP%"=="" (
    echo.
    echo [错误] 目标 IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验 IP 地址基本格式（需包含点号）
if "!TRIM_IP:.=!"=="!TRIM_IP!" (
    echo.
    echo [错误] IP 地址格式不合法，必须包含分段点号 [如 192.168.1.1]！
    pause
    endlocal
    exit /b 1
)

set "TARGET_MAC="
set /p "TARGET_MAC=请输入目标物理 MAC 地址 (如 00-11-22-33-44-55): "
if not defined TARGET_MAC (
    echo.
    echo [错误] 物理 MAC 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空，并规范化 MAC 分隔符
set "TRIM_MAC=%TARGET_MAC: =%"
if "%TRIM_MAC%"=="" (
    echo.
    echo [错误] 物理 MAC 地址不能为空！
    pause
    endlocal
    exit /b 1
)
set "TRIM_MAC=!TRIM_MAC::=-!"

set "DEFAULT_IFACE=以太网"
set "IFACE_NAME="
set /p "IFACE_NAME=请输入网络接口名称 (如 以太网 或 WLAN, 默认: !DEFAULT_IFACE!): "
if not defined IFACE_NAME set "IFACE_NAME=!DEFAULT_IFACE!"

set "CHECK_IFACE=!IFACE_NAME: =!"
if "!CHECK_IFACE!"=="" (
    set "TRIM_IFACE=!DEFAULT_IFACE!"
) else (
    for /f "tokens=* delims= " %%i in ("!IFACE_NAME!") do set "TRIM_IFACE=%%i"
)

echo.
echo [*] 目标 IP 地址: [!TRIM_IP!]
echo [*] 物理 MAC 地址: [!TRIM_MAC!]
echo [*] 目标网络接口: [!TRIM_IFACE!]
echo.
echo [*] 正在执行静态 IP-MAC 绑定 ...

REM 执行 netsh / arp 命令（由调度器推送至目标机，脚本内仅执行本地逻辑）
set "EXIT_CODE=1"
set "METHOD_USED="
set "ERR_TMP=%TEMP%\arp_bind_err_%random%.tmp"

netsh interface ipv4 add neighbors "!TRIM_IFACE!" "!TRIM_IP!" "!TRIM_MAC!" >"!ERR_TMP!" 2>&1
if !errorlevel! equ 0 (
    set "EXIT_CODE=0"
    set "METHOD_USED=netsh interface ipv4 add"
) else (
    netsh interface ipv4 set neighbors "!TRIM_IFACE!" "!TRIM_IP!" "!TRIM_MAC!" >"!ERR_TMP!" 2>&1
    if !errorlevel! equ 0 (
        set "EXIT_CODE=0"
        set "METHOD_USED=netsh interface ipv4 set"
    ) else (
        arp -s !TRIM_IP! !TRIM_MAC! >"!ERR_TMP!" 2>&1
        set "ARP_HAS_ERR=0"
        if exist "!ERR_TMP!" (
            for %%F in ("!ERR_TMP!") do if %%~zF gtr 0 set "ARP_HAS_ERR=1"
        )
        if "!ARP_HAS_ERR!"=="0" (
            arp -a !TRIM_IP! 2>nul | findstr /c:"!TRIM_IP!" >nul 2>&1
            if !errorlevel! equ 0 (
                set "EXIT_CODE=0"
                set "METHOD_USED=arp -s"
            )
        )
    )
)

echo.
if !EXIT_CODE! equ 0 (
    echo [成功] 静态 IP-MAC 绑定已成功生效！
    echo [配置] !TRIM_IP! -^> !TRIM_MAC! [接口: !TRIM_IFACE!]
    echo [方式] !METHOD_USED!
    echo [说明] 目标地址已固化为静态 [Static] 映射，可有效抵御局域网 ARP 欺骗与投毒。
    echo.
    echo [*] 当前绑定条目验证:
    arp -a !TRIM_IP! 2>nul
    netsh interface ipv4 show neighbors "!TRIM_IFACE!" 2>nul | findstr /c:"!TRIM_IP!"
) else (
    echo [失败] 静态 IP-MAC 绑定未成功完成。
    if exist "!ERR_TMP!" (
        for %%F in ("!ERR_TMP!") do if %%~zF gtr 0 (
            echo [系统返回信息]
            type "!ERR_TMP!"
        )
    )
    echo [排查建议]
    echo   1. 请确认当前命令窗口是否已通过管理员身份运行；
    echo   2. 请检查网络接口名称 [!TRIM_IFACE!] 是否存在且处于连接状态 [netsh interface ipv4 show interfaces]；
    echo   3. 请确认目标 IP [!TRIM_IP!] 与该网卡处于同一网段，否则 arp -a 不会显示跨网段条目。
)
if exist "!ERR_TMP!" del /f /q "!ERR_TMP!" >nul 2>&1
goto :END_SCRIPT

:OP_VIEW
echo.
echo ===================== 查看当前 ARP 映射与绑定状态 =====================
echo.
echo [*] 正在查询系统当前 ARP 缓存表 (arp -a) ...
echo ------------------------------------------------------

REM 执行 arp -a 命令读取当前 ARP 映射表（由调度器推送至目标机，脚本内仅执行本地逻辑）
arp -a
set "EXIT_CODE=!errorlevel!"

echo ------------------------------------------------------
echo.
echo [*] 映射类型说明：
echo   - static (静态): 手工或安全策略固化的绑定条目，不受恶意伪造 ARP 响应包影响
echo   - dynamic (动态): 通过网络广播动态学习的临时条目，易遭受局域网 ARP 欺骗篡改
echo.
goto :END_SCRIPT

:OP_DELETE
echo.
echo ===================== 删除/解除静态 IP-MAC 绑定 =====================
echo.

set "TARGET_IP="
set /p "TARGET_IP=请输入要解除静态绑定的目标 IP 地址 (如 192.168.1.1): "
if not defined TARGET_IP (
    echo.
    echo [错误] 目标 IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

REM 校验去除空格后是否为空
set "TRIM_IP=%TARGET_IP: =%"
if "%TRIM_IP%"=="" (
    echo.
    echo [错误] 目标 IP 地址不能为空！
    pause
    endlocal
    exit /b 1
)

set "DEFAULT_IFACE=以太网"
set "IFACE_NAME="
set /p "IFACE_NAME=请输入网络接口名称 (如 以太网 或 WLAN, 默认: !DEFAULT_IFACE!): "
if not defined IFACE_NAME set "IFACE_NAME=!DEFAULT_IFACE!"

set "CHECK_IFACE=!IFACE_NAME: =!"
if "!CHECK_IFACE!"=="" (
    set "TRIM_IFACE=!DEFAULT_IFACE!"
) else (
    for /f "tokens=* delims= " %%i in ("!IFACE_NAME!") do set "TRIM_IFACE=%%i"
)

echo.
echo [*] 正在解除 IP [!TRIM_IP!] 在接口 [!TRIM_IFACE!] 上的静态绑定 ...

REM 执行 netsh 与 arp 删除命令（由调度器推送至目标机，脚本内仅执行本地逻辑）
set "EXIT_CODE=1"
set "DEL_TMP=%TEMP%\arp_del_err_%random%.tmp"
netsh interface ipv4 delete neighbors "!TRIM_IFACE!" "!TRIM_IP!" >"!DEL_TMP!" 2>&1
if !errorlevel! equ 0 (
    set "EXIT_CODE=0"
) else (
    arp -d !TRIM_IP! >"!DEL_TMP!" 2>&1
    set "DEL_HAS_ERR=0"
    if exist "!DEL_TMP!" (
        for %%F in ("!DEL_TMP!") do if %%~zF gtr 0 set "DEL_HAS_ERR=1"
    )
    if "!DEL_HAS_ERR!"=="0" set "EXIT_CODE=0"
)
if exist "!DEL_TMP!" del /f /q "!DEL_TMP!" >nul 2>&1

echo.
if !EXIT_CODE! equ 0 (
    echo [成功] 已成功解除 IP [!TRIM_IP!] 的静态绑定条目。
    echo [说明] 该 IP 已恢复为动态 ARP 学习状态。
) else (
    echo [提示] 解除绑定命令执行完毕。
    echo [说明] 若该条目原本未被静态绑定，系统可能提示未找到对象。
)
goto :END_SCRIPT

:OP_AUTO_GATEWAY
echo.
echo ===================== 一键自动绑定当前默认网关 =====================
echo.
echo [*] 正在探测本地默认网关 IP 与活动网络适配器 ...

REM 1. 尝试从活动路由表中提取默认网关 IP（使用临时文件避免管道与括号嵌套语法冲突）
set "GW_IP="
set "ROUTE_TMP=%TEMP%\route_gw_%random%.tmp"
route print 0.0.0.0 > "!ROUTE_TMP!" 2>nul
if exist "!ROUTE_TMP!" (
    for /f "usebackq tokens=3" %%g in ("!ROUTE_TMP!") do (
        if not defined GW_IP (
            set "TEST_VAL=%%g"
            if not "!TEST_VAL:.=!"=="!TEST_VAL!" (
                if not "!TEST_VAL!"=="0.0.0.0" set "GW_IP=!TEST_VAL!"
            )
        )
    )
    del /f /q "!ROUTE_TMP!" >nul 2>&1
)

REM 2. 备用方案: 从 ipconfig 解析默认网关
if not defined GW_IP (
    set "IPCFG_TMP=%TEMP%\ipcfg_gw_%random%.tmp"
    ipconfig > "!IPCFG_TMP!" 2>nul
    if exist "!IPCFG_TMP!" (
        for /f "usebackq tokens=2 delims=:" %%g in ("!IPCFG_TMP!") do (
            if not defined GW_IP (
                set "TEMP_GW=%%g"
                set "TEMP_GW=!TEMP_GW: =!"
                if not "!TEMP_GW!"=="" (
                    if not "!TEMP_GW:.=!"=="!TEMP_GW!" (
                        if not "!TEMP_GW!"=="0.0.0.0" set "GW_IP=!TEMP_GW!"
                    )
                )
            )
        )
        del /f /q "!IPCFG_TMP!" >nul 2>&1
    )
)

if not defined GW_IP (
    echo [错误] 未能自动识别到本地默认网关 IP 地址！
    echo [提示] 请检查本机网络连接是否正常，或使用选项 1 手动指定绑定。
    pause
    endlocal
    exit /b 1
)

echo [*] 成功识别到默认网关 IP: [!GW_IP!]

REM 发送单次 ICMP Echo 探测请求，刷新并激活本地 ARP 缓存
echo [*] 正在向网关发送探测包以刷新 ARP 缓存表 ...
ping -n 1 -w 1000 !GW_IP! >nul 2>&1

REM 从 ARP 缓存表中提取网关对应的物理 MAC 地址（使用临时文件存储结果）
set "GW_MAC="
set "ARP_TMP=%TEMP%\arp_gw_%random%.tmp"
arp -a !GW_IP! > "!ARP_TMP!" 2>nul
if exist "!ARP_TMP!" (
    for /f "usebackq tokens=2" %%m in ("!ARP_TMP!") do (
        if not defined GW_MAC (
            set "TEST_MAC=%%m"
            if not "!TEST_MAC:-=!"=="!TEST_MAC!" set "GW_MAC=!TEST_MAC!"
        )
    )
    del /f /q "!ARP_TMP!" >nul 2>&1
)

if not defined GW_MAC (
    echo [错误] 未能在 ARP 缓存表中获取到网关 [!GW_IP!] 的 MAC 地址！
    echo [提示] 网关可能启用了防火墙禁 ping，请使用选项 1 手工输入网关 MAC 进行绑定。
    pause
    endlocal
    exit /b 1
)

set "GW_MAC=%GW_MAC: =%"
set "GW_MAC=!GW_MAC::=-!"

echo [*] 成功获取到网关物理 MAC: [!GW_MAC!]

set "DEFAULT_IFACE="
for /f "usebackq tokens=*" %%i in (powershell -NoProfile -Command "(Get-NetRoute -DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue ^| Sort-Object RouteMetric ^| Select-Object -First 1).InterfaceAlias" 2^>nul) do (
    if not defined DEFAULT_IFACE set "DEFAULT_IFACE=%%i"
)
if not defined DEFAULT_IFACE set "DEFAULT_IFACE=以太网"
echo [*] 选定网络接口: [!DEFAULT_IFACE!]
echo.
echo [*] 正在将默认网关 [!GW_IP!] -^> [!GW_MAC!] 执行静态绑定 ...

REM 执行静态绑定操作（由调度器推送至目标机，脚本内仅执行本地逻辑）
set "GW_BIND_OK=0"
set "GW_ERR_TMP=%TEMP%\arp_gw_err_%random%.tmp"
netsh interface ipv4 add neighbors "!DEFAULT_IFACE!" "!GW_IP!" "!GW_MAC!" >"!GW_ERR_TMP!" 2>&1
if !errorlevel! equ 0 (
    set "GW_BIND_OK=1"
) else (
    netsh interface ipv4 set neighbors "!DEFAULT_IFACE!" "!GW_IP!" "!GW_MAC!" >"!GW_ERR_TMP!" 2>&1
    if !errorlevel! equ 0 (
        set "GW_BIND_OK=1"
    ) else (
        arp -s !GW_IP! !GW_MAC! >"!GW_ERR_TMP!" 2>&1
        set "GW_HAS_ERR=0"
        if exist "!GW_ERR_TMP!" (
            for %%F in ("!GW_ERR_TMP!") do if %%~zF gtr 0 set "GW_HAS_ERR=1"
        )
        if "!GW_HAS_ERR!"=="0" set "GW_BIND_OK=1"
    )
)
if exist "!GW_ERR_TMP!" del /f /q "!GW_ERR_TMP!" >nul 2>&1

echo.
if "!GW_BIND_OK!"=="1" (
    echo [成功] 默认网关静态绑定已成功完成！
    echo [配置] 网关 IP: !GW_IP! -^> 网关 MAC: !GW_MAC! [接口: !DEFAULT_IFACE!]
    echo [防护效果] 已固化网关通信链路，黑客在同局域网内发起的网关 ARP 欺骗与断网攻击将被直接免疫！
    echo.
    echo [*] 当前网关条目验证:
    arp -a !GW_IP! 2>nul
    set "EXIT_CODE=0"
) else (
    echo [失败] 绑定网关未成功完成。
    echo [提示] 请确认当前是否以管理员权限运行。
    set "EXIT_CODE=1"
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal & exit /b %EXIT_CODE%
