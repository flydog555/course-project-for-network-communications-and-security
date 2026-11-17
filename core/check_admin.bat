@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  core/check_admin.bat
REM  功能：UAC 管理员权限检测与自动提权调度器
REM  规范：
REM    2. 支持作为子程序调用（call check_admin.bat），检测权限并返回 errorlevel（0=是，1=否）
REM    3. 支持传入参数 /elevate 或在无管理员权限时弹出 UAC 提权请求并重新拉起脚本
REM    4. 兼容直接运行、子模块调用及 SSH/无控制台环境
REM ==============================================================================


REM 1. 检测当前是否具备管理员权限
REM 采用 net session 和 fltmc 双重校验，确保准确可靠
net session >nul 2>&1
if %errorlevel% equ 0 (
    endlocal
    exit /b 0
)

fltmc >nul 2>&1
if %errorlevel% equ 0 (
    endlocal
    exit /b 0
)

REM 2. 若未具备管理员权限，分析调用参数
REM 参数模式：
REM   check_admin.bat /check   -> 仅静默检查，不提示不提权，返回 1
REM   check_admin.bat /prompt  -> 打印错误与提示信息，暂停后返回 1（默认模式）
REM   check_admin.bat /elevate [目标脚本路径] [可选参数...] -> 自动弹出 UAC 提权并以管理员身份启动目标脚本

set "ACTION_MODE=%~1"

if /i "%ACTION_MODE%"=="/check" (
    endlocal
    exit /b 1
)

if /i "%ACTION_MODE%"=="/elevate" (
    goto :DO_ELEVATE
)

REM 3. 默认交互式提示模式（/prompt 或无参数时）
echo [警告] 当前未检测到管理员权限！
echo [提示] 该操作涉及系统底层或网络配置（如 hosts、ARP 绑定、用户管理等），需要管理员特权。
echo.
echo 是否尝试申请管理员权限并重新运行？(Y/N, 默认 Y): 
set "REQ_UAC="
set /p "REQ_UAC="
if not defined REQ_UAC set "REQ_UAC=Y"
set "TRIM_UAC=%REQ_UAC: =%"

if /i "!TRIM_UAC!"=="Y" (
    goto :DO_ELEVATE
) else (
    echo [*] 已取消提权申请。
    endlocal
    exit /b 1
)

:DO_ELEVATE
REM 4. 自动提权逻辑
REM 如果提供了第二个参数，则提权启动该参数指定的脚本；否则提权重新启动调用者或当前窗口
set "TARGET_CMD=%~2"
if not defined TARGET_CMD (
    REM 默认尝试以管理员身份重新运行 main.bat（如果存在）或启动提权 CMD
    if exist "%~dp0..\main.bat" (
        set "TARGET_CMD=%~dp0..\main.bat"
    ) else (
        set "TARGET_CMD=%comspec%"
    )
)

echo [*] 正在请求 UAC 提权提升至管理员身份 ...

REM 优先尝试 PowerShell Start-Process -Verb RunAs 提权
where powershell >nul 2>&1
if %errorlevel% equ 0 (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process cmd.exe -ArgumentList '/c \"\"%TARGET_CMD%\"\"' -Verb RunAs" >nul 2>&1
    if !errorlevel! equ 0 (
        echo [成功] 已发起 UAC 提权请求，请在弹出的系统对话框中点击“是”。
        endlocal
        exit /b 0
    )
)

REM 备选方案：通过 VBScript 临时脚本触发 Shell.Application.ShellExecute RunAs
set "VBS_TEMP=%TEMP%\uac_elevate_%RANDOM%.vbs"
(
    echo Set UAC = CreateObject^("Shell.Application"^)
    echo UAC.ShellExecute "cmd.exe", "/c """"%TARGET_CMD%""""", "", "runas", 1
) > "%VBS_TEMP%"

if exist "%VBS_TEMP%" (
    cscript //nologo "%VBS_TEMP%" >nul 2>&1
    del /f /q "%VBS_TEMP%" >nul 2>&1
    echo [成功] 已通过 VBScript 发起 UAC 提权请求。
    endlocal
    exit /b 0
)

echo [错误] 自动申请提权失败！请手动右键脚本并选择“以管理员身份运行”。
endlocal
exit /b 1
