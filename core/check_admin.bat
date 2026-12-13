@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  core/check_admin.bat - UAC 管理员权限检测与自动提权公共库
REM  作用：修改 hosts、设置 ARP 静态绑定、添加防火墙规则等都需要系统管理员权限，
REM        本脚本用于统一检测当前进程是否具备管理员特权，并在需要时触发 UAC 提权。
REM  调用方式：
REM    check_admin.bat /check              -> 仅静默检测，返回 0(有权限) 或 1(无权限)
REM    check_admin.bat /prompt             -> 提示用户并询问是否提权（默认模式）
REM    check_admin.bat /elevate [脚本路径] -> 直接弹出 UAC 框并以管理员身份重启指定脚本
REM ==============================================================================


REM 1. 检测当前是否具备管理员权限
REM 这里采用 net session 和 fltmc 双重检测：
REM   - net session 正常情况下只有管理员能执行成功；
REM   - 如果目标机禁用了 Server 服务导致 net session 误判，还可以用 fltmc（筛选器管理器）兜底；
REM   - >nul 2>&1 的意思是把正常输出和错误输出都屏蔽掉，只保留退出码 errorlevel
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

REM 2. 走到这里说明当前不是管理员权限，接下来根据传入的第一个参数决定处理方式
REM %~1 中的波浪号 ~ 表示自动去掉参数两端可能存在的双引号
set "ACTION_MODE=%~1"

if /i "%ACTION_MODE%"=="/check" (
    endlocal
    exit /b 1
)

if /i "%ACTION_MODE%"=="/elevate" (
    goto :DO_ELEVATE
)

REM 3. 默认交互式提示模式（未传参或传入 /prompt 时进入）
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
REM 4. 自动 UAC 提权逻辑
REM 如果调用时传了第二个参数（%~2），就以管理员身份运行那个指定脚本；没传则默认重新拉起 main.bat
set "TARGET_CMD=%~2"
if not defined TARGET_CMD (
    if exist "%~dp0..\main.bat" (
        set "TARGET_CMD=%~dp0..\main.bat"
    ) else (
        REM %comspec% 是 Windows 环境变量，指向系统自带的 cmd.exe 路径
        set "TARGET_CMD=%comspec%"
    )
)

echo [*] 正在请求 UAC 提权提升至管理员身份 ...

REM 优先方案：用 PowerShell 的 Start-Process -Verb RunAs 触发系统 UAC 弹窗
where powershell >nul 2>&1
if %errorlevel% equ 0 (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process cmd.exe -ArgumentList '/c \"\"%TARGET_CMD%\"\"' -Verb RunAs" >nul 2>&1
    if !errorlevel! equ 0 (
        echo [成功] 已发起 UAC 提权请求，请在弹出的系统对话框中点击“是”。
        endlocal
        exit /b 0
    )
)

REM 备选方案：如果 PowerShell 被策略禁用，则动态生成一个临时 VBScript 调用 ShellExecute("runas")
REM 注意：批处理里 ^ 是转义符，用来把圆括号 ^( ^) 当作普通文本 echo 到 .vbs 文件里
set "VBS_TEMP=%TEMP%\uac_elevate_%RANDOM%.vbs"
(
    echo Set UAC = CreateObject^("Shell.Application"^)
    echo UAC.ShellExecute "cmd.exe", "/c """"%TARGET_CMD%""""", "", "runas", 1
) > "%VBS_TEMP%"

if exist "%VBS_TEMP%" (
    cscript //nologo "%VBS_TEMP%" >nul 2>&1
    REM 用完之后立即删除临时脚本，避免留下垃圾文件
    del /f /q "%VBS_TEMP%" >nul 2>&1
    echo [成功] 已通过 VBScript 发起 UAC 提权请求。
    endlocal
    exit /b 0
)

echo [错误] 自动申请提权失败！请手动右键脚本并选择“以管理员身份运行”。
endlocal
exit /b 1
