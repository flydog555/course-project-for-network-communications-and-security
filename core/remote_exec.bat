@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  core/remote_exec.bat
REM  功能：远程执行调度器（Ansible Agentless 模式）
REM  流程：
REM    1. 检测 SSH 互信连接状态
REM    2. 将本地指定的子模块 .bat 推送至目标机 C:\Windows\Temp\
REM    3. 挂载伪终端 (ssh -t) 远程执行临时脚本，支持交互输入与原生回显
REM    4. 自动安全清理远程临时脚本（无痕运维）
REM    5. 若产生报表（TXT/CSV），通过 scp 自动同步回本地 output/reports 目录
REM ==============================================================================

REM 1. 检查调用参数
set "TARGET_BAT=%~1"
if not defined TARGET_BAT (
    echo [错误] remote_exec.bat 需要传入要执行的本地模块脚本路径！
    endlocal
    exit /b 1
)

if not exist "%TARGET_BAT%" (
    echo [错误] 目标模块脚本不存在: "%TARGET_BAT%"
    endlocal
    exit /b 1
)

REM 提取脚本文件名（如 1_kill_process.bat）
for %%F in ("%TARGET_BAT%") do set "SCRIPT_NAME=%%~nxF"

REM 2. 加载全局配置
if not defined REMOTE_HOST (
    if exist "%~dp0..\config.bat" call "%~dp0..\config.bat"
)

REM 校验密钥参数
set "SSH_OPT_KEY="
if exist "%SSH_KEY_PATH%" (
    set "SSH_OPT_KEY=-i "%SSH_KEY_PATH%""
)

REM 3. 执行前探测互信状态
call "%~dp0remote_auth.bat" check
if %errorlevel% neq 0 (
    echo.
    echo ==============================================================================
    echo [警告] 未检测到与目标主机 [%REMOTE_HOST%:%REMOTE_PORT%] 的 SSH 免密互信！
    echo ==============================================================================
    echo 请先在主菜单进入 [SSH 互信认证配置] 部署公钥，或按任意键尝试带凭据连接...
    pause
)

REM 4. 远程推送脚本（第一步：SCP 上传）
echo [*] 正在将模块 [%SCRIPT_NAME%] 推送至目标机临时目录...
set "REMOTE_FILE=%REMOTE_TEMP_DIR%\%SCRIPT_NAME%"

scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o StrictHostKeyChecking=accept-new "%TARGET_BAT%" %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_FILE%" >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 文件推送失败！请检查目标机网络连通性或管理员权限。
    endlocal
    exit /b 1
)

echo [√] 推送成功。正在挂载伪终端启动远程执行...
echo ------------------------------------------------------------------------------

REM 5. 远程调用执行（第二步：ssh -t 伪终端交互执行）
ssh %SSH_OPT_KEY% -p %REMOTE_PORT% -t -o StrictHostKeyChecking=accept-new %REMOTE_USER%@%REMOTE_HOST% "cmd.exe /c call %REMOTE_FILE%"
set "REMOTE_RET=%errorlevel%"

echo ------------------------------------------------------------------------------
echo [*] 远程执行结束，退出码: %REMOTE_RET%

REM 6. 无痕清理与资源回收（第三步：清理远程临时文件）
echo [*] 正在无痕清理远程临时脚本...
ssh %SSH_OPT_KEY% -p %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST% "del /f /q %REMOTE_FILE% >nul 2>&1"

REM 7. 如果模块生成了 reports，自动拉取最新报表
if not exist "%REPORT_DIR%" mkdir "%REPORT_DIR%"
for %%R in ("%REMOTE_TEMP_DIR%") do set "REMOTE_ALT_REPORT_DIR=%%~dpRoutput\reports"
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_ALT_REPORT_DIR%\*_Report_*.csv" "%REPORT_DIR%" >nul 2>&1
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_ALT_REPORT_DIR%\*_Report_*.txt" "%REPORT_DIR%" >nul 2>&1
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_TEMP_DIR%\*_Report_*.csv" "%REPORT_DIR%" >nul 2>&1
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_TEMP_DIR%\*_Report_*.txt" "%REPORT_DIR%" >nul 2>&1

endlocal & exit /b %REMOTE_RET%
