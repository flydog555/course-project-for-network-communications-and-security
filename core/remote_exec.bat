@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  core/remote_exec.bat - 远程执行调度器（借鉴 Ansible Agentless 无代理模式）
REM  设计思路：
REM    被控端不需要提前安装任何客户端或拷贝整个代码库，只需要开启 OpenSSH 服务即可。
REM    每次执行某个功能时，由本调度器按以下流程动态完成远程运维：
REM      1. 调用 remote_auth.bat check 探测 SSH 密钥免密互信状态
REM      2. 通过 scp 将本地指定的子模块 .bat 推送至目标机 C:\Windows\Temp\
REM      3. 使用 ssh -t 挂载伪终端执行该临时脚本（保证 set /p 交互输入正常）
REM      4. 记录退出码后，立即通过 SSH 删除目标机上的临时脚本（无痕运维）
REM      5. 如果模块生成了 TXT/CSV 报表，自动通过 scp 拉取回本地 output\reports 目录
REM ==============================================================================

REM 1. 校验传入的第一个参数（本地待执行的模块脚本路径）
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

REM 使用 %%~nxF 提取纯文件名和扩展名（如把 ...\modules\1_kill_process.bat 提取为 1_kill_process.bat）
for %%F in ("%TARGET_BAT%") do set "SCRIPT_NAME=%%~nxF"

REM 2. 确保全局配置已加载（支持单独测试本调度器）
if not defined REMOTE_HOST (
    if exist "%~dp0..\config.bat" call "%~dp0..\config.bat"
)

REM 如果本地存在配置好的私钥文件，就加上 -i 参数指定使用它
set "SSH_OPT_KEY="
if exist "%SSH_KEY_PATH%" (
    set "SSH_OPT_KEY=-i "%SSH_KEY_PATH%""
)

REM 3. 推送前先做一次静默互信检测，若未建立互信则给用户明确提示
call "%~dp0remote_auth.bat" check
if %errorlevel% neq 0 (
    echo.
    echo ==============================================================================
    echo [警告] 未检测到与目标主机 [%REMOTE_HOST%:%REMOTE_PORT%] 的 SSH 免密互信！
    echo ==============================================================================
    echo 请先在主菜单进入 [SSH 互信认证配置] 部署公钥，或按任意键尝试带凭据连接...
    pause
)

REM 4. 第一步：通过 SCP 把子模块脚本上传到目标机的临时目录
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

REM 5. 第二步：通过 ssh -t 挂载伪终端执行远程脚本
REM 说明：相比直接用管道喂入脚本，落地执行配合 -t 伪终端能完整支持 set /p 输入、goto 跳转与 pause 暂停
ssh %SSH_OPT_KEY% -p %REMOTE_PORT% -t -o StrictHostKeyChecking=accept-new %REMOTE_USER%@%REMOTE_HOST% "cmd.exe /c call %REMOTE_FILE%"
set "REMOTE_RET=%errorlevel%"

echo ------------------------------------------------------------------------------
echo [*] 远程执行结束，退出码: %REMOTE_RET%

REM 6. 第三步：清理目标机临时目录中的脚本文件，不残留痕迹
echo [*] 正在无痕清理远程临时脚本...
ssh %SSH_OPT_KEY% -p %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST% "del /f /q %REMOTE_FILE% >nul 2>&1"

REM 7. 第四步：拉取报表（07/10/12 等模块会生成报表；因为脚本落在了 C:\Windows\Temp，
REM    所以脚本里的 %~dp0..\output\reports 会解析成 C:\Windows\output\reports，这里两处路径都尝试拉取）
if not exist "%REPORT_DIR%" mkdir "%REPORT_DIR%"
for %%R in ("%REMOTE_TEMP_DIR%") do set "REMOTE_ALT_REPORT_DIR=%%~dpRoutput\reports"
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_ALT_REPORT_DIR%\*_Report_*.csv" "%REPORT_DIR%" >nul 2>&1
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_ALT_REPORT_DIR%\*_Report_*.txt" "%REPORT_DIR%" >nul 2>&1
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_TEMP_DIR%\*_Report_*.csv" "%REPORT_DIR%" >nul 2>&1
scp %SSH_OPT_KEY% -P %REMOTE_PORT% -o BatchMode=yes %REMOTE_USER%@%REMOTE_HOST%:"%REMOTE_TEMP_DIR%\*_Report_*.txt" "%REPORT_DIR%" >nul 2>&1

endlocal & exit /b %REMOTE_RET%
