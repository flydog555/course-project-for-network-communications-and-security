@echo off
REM 关闭命令行回显，只显示自己 echo 出来的菜单与提示信息
REM 开启 setlocal 隔离局部变量，enabledelayedexpansion 允许在括号/循环块中用 !变量! 读取最新值
setlocal enabledelayedexpansion

REM ==============================================================================
REM  main.bat - 主控交互入口
REM  项目：通信安全课程报告 - Windows 远程系统与网络安全管理工具包
REM  设计思路：
REM    1. 采用模块化架构，主菜单只负责界面展示和调度，不写具体业务命令
REM    2. 支持“远程执行模式 (SSH Agentless)”和“本机模式”一键切换，方便调试和演示
REM ==============================================================================

REM 设置控制台窗口标题
title Windows 远程系统与网络安全管理工具包 - 通信安全课程设计

REM 1. 启动前先检查输出目录是否存在，没有的话自动创建，防止后续导出报表报错
if not exist "%~dp0output\reports" mkdir "%~dp0output\reports"
if not exist "%~dp0output\logs" mkdir "%~dp0output\logs"

REM 2. 加载全局配置文件 config.bat
REM 注意：批处理调用另一个 .bat 必须加 call，否则执行完子脚本后不会返回当前主程序
if exist "%~dp0config.bat" (
    call "%~dp0config.bat"
) else (
    REM 如果找不到配置文件，就先给一套保底的默认参数
    set "REMOTE_HOST=127.0.0.1"
    set "REMOTE_PORT=22"
    set "REMOTE_USER=Administrator"
    set "DEFAULT_EXEC_MODE=1"
)

REM 记录当前运行模式：1=远程 (SSH推送)，0=本地直接运行
set "CURRENT_MODE=%DEFAULT_EXEC_MODE%"

:MAIN_MENU
REM 每次回到主菜单时清屏，保持界面清晰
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

REM 每次输入前先清空变量，避免直接按回车时沿用上一次的选项
set "CHOICE="
set /p "CHOICE=请选择操作编号: "

if not defined CHOICE goto :MAIN_MENU

REM 匹配功能编号（if /i 表示不区分大小写；同时兼容输入 01 和 1 两种习惯）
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

REM 进入 SSH 密钥对互信认证管理子菜单
if /i "%CHOICE%"=="A" (
    call "%~dp0core\remote_auth.bat"
    goto :MAIN_MENU
)

REM 切换远程/本地模式：注意这里在括号块内修改并判断变量，因此使用 !CURRENT_MODE!
if /i "%CHOICE%"=="M" (
    if "!CURRENT_MODE!"=="1" (
        set "CURRENT_MODE=0"
    ) else (
        set "CURRENT_MODE=1"
    )
    goto :MAIN_MENU
)

REM 退出主程序（用 exit /b 0 正常退出批处理）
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
REM 执行调度逻辑：根据 CURRENT_MODE 决定在本机运行还是通过 remote_exec 推送到远程主机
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
    REM 远程模式：把子模块路径交给调度器，由它完成上传、伪终端执行、清理和拉取报表
    call "%~dp0core\remote_exec.bat" "%MOD_FILE%"
) else (
    echo ==============================================================================
    echo [*] 正在以【本机模式】直接执行: %MOD_FILE%
    echo ==============================================================================
    REM 本机模式：直接在当前窗口调用对应的子模块脚本
    call "%MOD_FILE%"
)

echo.
echo ==============================================================================
echo [*] 模块执行已完成，按任意键返回主菜单...
pause >nul
goto :MAIN_MENU
