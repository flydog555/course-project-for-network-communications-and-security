@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  main.bat
REM  项目：通信安全课程报告 - Windows 远程系统与网络安全管理工具包
REM  功能：主控交互入口，统一调度 10 项功能子模块与 SSH 密钥互信核心库
REM ==============================================================================

title Windows 远程系统与网络安全管理工具包 - 通信安全课程设计

REM 1. 确保必要的目录结构存在
if not exist "%~dp0output\reports" mkdir "%~dp0output\reports"
if not exist "%~dp0output\logs" mkdir "%~dp0output\logs"

REM 2. 加载全局配置
if exist "%~dp0config.bat" (
    call "%~dp0config.bat"
) else (
    set "REMOTE_HOST=127.0.0.1"
    set "REMOTE_PORT=22"
    set "REMOTE_USER=Administrator"
    set "DEFAULT_EXEC_MODE=1"
)

REM 运行模式状态：1=远程 (SSH推送), 0=本地
set "CURRENT_MODE=%DEFAULT_EXEC_MODE%"

:MAIN_MENU
cls
echo ==============================================================================
echo       《通信安全课程报告》Windows 批处理远程系统与网络管理工具包
echo ==============================================================================
echo [连接状态] 
if "%CURRENT_MODE%"=="1" (
    echo   运行模式: [远程执行模式 - SSH Agentless]
    echo   目标主机: %REMOTE_USER%@%REMOTE_HOST%:%REMOTE_PORT%
) else (
    echo   运行模式: [本机直接执行模式]
)
echo ==============================================================================
echo.
echo  ---【系统与进程安全管理】---
echo   [01] 远程/本地 关闭指定进程          (taskkill /f)
echo   [02] 远程/本地 清理系统垃圾与缓存     (Temp / 系统瘦身)
echo   [03] 远程/本地 屏蔽或重定向指定网站   (hosts 安全重定向)
echo   [04] 远程/本地 关闭或重启计算机       (shutdown 调度)
echo   [05] 远程/本地 管理员账户安全管理     (net user 增删查)
echo.
echo  ---【网络通信与安全防御】---
echo   [06] IP-MAC 静态绑定防 ARP 欺骗       (netsh / arp -s)
echo   [07] 导出当前网络连接状态 (TXT/CSV)   (netstat 提取解析)
echo   [08] 远程/本地 指定时间计划任务       (schtasks 调度)
echo   [09] 刷新 DNS 解析缓存                (ipconfig /flushdns)
echo   [10] 导出当前运行进程报表 (TXT/CSV)   (tasklist 结构化导出)
echo   [11] 防火墙动态封禁与高危端口管控     (netsh advfirewall)
echo   [12] 进程-网络连接 PID 关联审计       (netstat + tasklist)
echo.
echo  ---【核心认证与配置】---
echo   [A]  SSH 密钥对互信认证中心 (非对称加密 / 探测 / 部署)
echo   [M]  切换当前运行模式 (当前: !CURRENT_MODE! [1=远程, 0=本地])
echo   [Q]  退出管理控制台
echo ==============================================================================
echo.

set "CHOICE="
set /p "CHOICE=请选择操作编号: "

if not defined CHOICE goto :MAIN_MENU

REM 处理功能编号对应
if /i "%CHOICE%"=="01" set "MOD_FILE=%~dp0modules\1_kill_process.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="1"  set "MOD_FILE=%~dp0modules\1_kill_process.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="02" set "MOD_FILE=%~dp0modules\2_clean_temp.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="2"  set "MOD_FILE=%~dp0modules\2_clean_temp.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="03" set "MOD_FILE=%~dp0modules\3_hosts_redirect.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="3"  set "MOD_FILE=%~dp0modules\3_hosts_redirect.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="04" set "MOD_FILE=%~dp0modules\4_shutdown.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="4"  set "MOD_FILE=%~dp0modules\4_shutdown.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="05" set "MOD_FILE=%~dp0modules\5_user_manager.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="5"  set "MOD_FILE=%~dp0modules\5_user_manager.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="06" set "MOD_FILE=%~dp0modules\6_arp_bind.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="6"  set "MOD_FILE=%~dp0modules\6_arp_bind.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="07" set "MOD_FILE=%~dp0modules\7_net_status.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="7"  set "MOD_FILE=%~dp0modules\7_net_status.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="08" set "MOD_FILE=%~dp0modules\8_schedule_task.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="8"  set "MOD_FILE=%~dp0modules\8_schedule_task.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="09" set "MOD_FILE=%~dp0modules\9_flush_dns.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="9"  set "MOD_FILE=%~dp0modules\9_flush_dns.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="10" set "MOD_FILE=%~dp0modules\10_export_process.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="11" set "MOD_FILE=%~dp0modules\11_firewall_guard.bat" & goto :EXEC_MOD
if /i "%CHOICE%"=="12" set "MOD_FILE=%~dp0modules\12_proc_net_audit.bat" & goto :EXEC_MOD

REM 处理管理命令
if /i "%CHOICE%"=="A" (
    call "%~dp0core\remote_auth.bat"
    goto :MAIN_MENU
)

if /i "%CHOICE%"=="M" (
    if "!CURRENT_MODE!"=="1" (
        set "CURRENT_MODE=0"
    ) else (
        set "CURRENT_MODE=1"
    )
    goto :MAIN_MENU
)

if /i "%CHOICE%"=="Q" (
    echo.
    echo [*] 正在退出控制台，感谢使用！
    timeout /t 1 >nul
    endlocal
    exit /b 0
)

echo [错误] 无效的编号选项，请重新输入！
pause
goto :MAIN_MENU

REM ==============================================================================
REM 执行调度逻辑：根据 CURRENT_MODE 选择直接调用还是经由 remote_exec 远程推送
REM ==============================================================================
:EXEC_MOD
if not exist "%MOD_FILE%" (
    echo [错误] 模块文件不存在: "%MOD_FILE%"
    pause
    goto :MAIN_MENU
)

cls
if "%CURRENT_MODE%"=="1" (
    echo ==============================================================================
    echo [*] 正在以【远程模式】调度执行: %MOD_FILE%
    echo ==============================================================================
    call "%~dp0core\remote_exec.bat" "%MOD_FILE%"
) else (
    echo ==============================================================================
    echo [*] 正在以【本机模式】直接执行: %MOD_FILE%
    echo ==============================================================================
    call "%MOD_FILE%"
)

echo.
echo ==============================================================================
echo [*] 模块执行已完成，按任意键返回主菜单...
pause >nul
goto :MAIN_MENU
