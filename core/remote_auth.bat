@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  core/remote_auth.bat
REM  功能：基于 SSH 密钥对（公私钥非对称加密）的互信检测、密钥生成与公钥分发
REM  规范与安全要求：
REM    1. 检测本机 OpenSSH 客户端环境
REM    2. 检测本地密钥对（Ed25519 / RSA），支持一键生成
REM    3. 支持远程 SSH 互信免密连通性探测（BatchMode=yes，超时控制）
REM    4. 支持一键部署公钥至目标机（自动适配 Windows OpenSSH 的 administrators_authorized_keys）
REM ==============================================================================

REM 加载全局配置
if not defined REMOTE_HOST (
    if exist "%~dp0..\config.bat" call "%~dp0..\config.bat"
)

set "AUTH_ACTION=%~1"
if not defined AUTH_ACTION set "AUTH_ACTION=menu"

if /i "%AUTH_ACTION%"=="check" goto :DO_CHECK_SILENT
if /i "%AUTH_ACTION%"=="deploy" goto :DO_DEPLOY_PUBKEY
if /i "%AUTH_ACTION%"=="genkey" goto :DO_GENERATE_KEY
if /i "%AUTH_ACTION%"=="test" goto :DO_TEST_VERBOSE

:MENU
cls
echo ==============================================================================
echo           通信安全核心库：SSH 密钥对互信认证管理器 (非对称加密)
echo ==============================================================================
echo 当前配置：
echo   - 目标主机: %REMOTE_HOST%:%REMOTE_PORT%
echo   - 登录账户: %REMOTE_USER%
echo   - 本地私钥: %SSH_KEY_PATH%
echo ==============================================================================
echo.
echo   [1] 探测当前 SSH 互信免密连通性
echo   [2] 检查 / 生成本地 SSH 密钥对 (ed25519 / rsa)
echo   [3] 部署本地公钥到目标主机 (建立互信)
echo   [4] 修改目标连接参数 (IP / 端口 / 用户名)
echo   [0] 返回主菜单
echo.
set "AUTH_CHOICE="
set /p "AUTH_CHOICE=请输入选项编号 [0-4]: "

if "%AUTH_CHOICE%"=="1" goto :DO_TEST_VERBOSE
if "%AUTH_CHOICE%"=="2" goto :DO_GENERATE_KEY
if "%AUTH_CHOICE%"=="3" goto :DO_DEPLOY_PUBKEY
if "%AUTH_CHOICE%"=="4" goto :DO_CONFIG_EDIT
if "%AUTH_CHOICE%"=="0" (
    endlocal
    exit /b 0
)

echo [提示] 输入无效，请按任意键重试...
pause >nul
goto :MENU

REM ==============================================================================
REM 子程序：静默检测连通性（供 main.bat 或 remote_exec 调用，仅返回 errorlevel）
REM 返回码：0=互信正常，1=认证失败或无法连接
REM ==============================================================================
:DO_CHECK_SILENT
where ssh >nul 2>&1
if %errorlevel% neq 0 (
    endlocal
    exit /b 1
)

REM 校验私钥参数
set "KEY_ARG="
if exist "%SSH_KEY_PATH%" (
    set "KEY_ARG=-i "%SSH_KEY_PATH%""
)

REM 使用 BatchMode=yes 静默探测，避免阻塞控制台输入密码
ssh %KEY_ARG% -p %REMOTE_PORT% -o BatchMode=yes -o ConnectTimeout=4 -o StrictHostKeyChecking=accept-new %REMOTE_USER%@%REMOTE_HOST% "echo 1" >nul 2>&1
set "CHK_RET=%errorlevel%"
chcp 936 >nul 2>&1
if !CHK_RET! equ 0 (
    endlocal
    exit /b 0
) else (
    endlocal
    exit /b 1
)

REM ==============================================================================
REM 子程序：详细交互式免密探测
REM ==============================================================================
:DO_TEST_VERBOSE
echo.
echo [*] 正在校验本地 OpenSSH 环境...
where ssh >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 本机未检测到 ssh 命令，请确保已启用 Windows 原生 OpenSSH Client。
    pause
    goto :MENU
)

echo [*] 正在发起非对称密钥安全握手探测...
echo     目标: %REMOTE_USER%@%REMOTE_HOST%:%REMOTE_PORT%
set "KEY_ARG="
if exist "%SSH_KEY_PATH%" (
    set "KEY_ARG=-i "%SSH_KEY_PATH%""
    echo     使用私钥: %SSH_KEY_PATH%
) else (
    echo     [提示] 未指定私钥或私钥不存在，将使用 SSH 默认密钥链。
)

ssh %KEY_ARG% -p %REMOTE_PORT% -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new %REMOTE_USER%@%REMOTE_HOST% "echo [SSH_AUTH_SUCCESS]" >nul 2>&1
set "TEST_RET=%errorlevel%"
chcp 936 >nul 2>&1

if !TEST_RET! equ 0 (
    echo.
    echo ==============================================================================
    echo [√ 成功] SSH 密钥对互信认证通过！已具备免密远程执行权限。
    echo ==============================================================================
) else (
    echo.
    echo ==============================================================================
    echo [× 失败] 无法建立 SSH 免密连接！
    echo 可能原因：
    echo   1. 目标主机未开启 OpenSSH Server 服务或网络不可达；
    echo   2. 本地公钥尚未推送到目标机的 authorized_keys；
    echo   3. 权限配置问题（Windows 管理员需写入 administrators_authorized_keys）；
    echo   4. 连接超时或防火墙/安全组阻断了 %REMOTE_PORT% 端口。
    echo ==============================================================================
)
echo.
pause
goto :MENU

REM ==============================================================================
REM 子程序：检查或生成本地 SSH 密钥对
REM ==============================================================================
:DO_GENERATE_KEY
echo.
echo [*] 正在检测本地密钥文件...
set "PUB_PATH=%SSH_KEY_PATH%.pub"

if exist "%SSH_KEY_PATH%" (
    echo [√] 检测到已有私钥: %SSH_KEY_PATH%
    if exist "%PUB_PATH%" (
        echo [√] 检测到匹配公钥: %PUB_PATH%
    ) else (
        echo [!] 警告: 未找到公钥 %PUB_PATH%
    )
    echo.
    set "REGEN="
    set /p "REGEN=是否重新生成新的密钥对？(y/N): "
    if /i not "!REGEN!"=="y" goto :KEY_DONE
)

if not exist "%USERPROFILE%\.ssh" mkdir "%USERPROFILE%\.ssh"

echo.
echo [*] 正在生成高安全性 Ed25519 密钥对...
ssh-keygen -t ed25519 -f "%USERPROFILE%\.ssh\id_ed25519" -N "" -C "BatchAdmin_%USERNAME%_%COMPUTERNAME%"
set "GEN_RET=%errorlevel%"
chcp 936 >nul 2>&1
if !GEN_RET! neq 0 (
    echo [*] Ed25519 生成失败，降级尝试生成 RSA 4096 密钥对...
    ssh-keygen -t rsa -b 4096 -f "%USERPROFILE%\.ssh\id_rsa" -N "" -C "BatchAdmin_%USERNAME%_%COMPUTERNAME%"
    chcp 936 >nul 2>&1
    set "SSH_KEY_PATH=%USERPROFILE%\.ssh\id_rsa"
) else (
    set "SSH_KEY_PATH=%USERPROFILE%\.ssh\id_ed25519"
)
set "PUB_PATH=%SSH_KEY_PATH%.pub"

:KEY_DONE
echo.
if exist "%PUB_PATH%" (
    echo [公钥指纹与内容 preview]:
    type "%PUB_PATH%"
)
echo.
echo 密钥对已准备就绪。
pause
goto :MENU

REM ==============================================================================
REM 子程序：部署公钥到被控端（一键互信建立）
REM ==============================================================================
:DO_DEPLOY_PUBKEY
set "PUB_PATH=%SSH_KEY_PATH%.pub"
if not exist "%PUB_PATH%" (
    echo [错误] 未找到公钥文件: %PUB_PATH%
    echo 请先选择 [2] 生成密钥对后再执行部署。
    pause
    goto :MENU
)

echo.
echo ==============================================================================
echo                  部署公钥至目标 Windows 主机 (建立互信)
echo ==============================================================================
echo 目标: %REMOTE_USER%@%REMOTE_HOST%:%REMOTE_PORT%
echo 公钥: %PUB_PATH%
echo.
echo 说明：首次分发公钥需要输入一次被控端主机的密码。
echo       脚本将自动适配 Windows 管理员权限下的授权密钥文件路径。
echo ==============================================================================
echo.
set "CONFIRM="
set /p "CONFIRM=确认开始部署？(Y/n): "
if /i "%CONFIRM%"=="n" goto :MENU

echo [*] 正在构造安全部署指令...
set "PS_B64="
set "B64_TMP=%TEMP%\ssh_deploy_b64.tmp"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$pub = (([System.IO.File]::ReadAllLines($env:PUB_PATH)) | Where-Object { -not [string]::IsNullOrWhiteSpace($_) } | Select-Object -First 1); if ([string]::IsNullOrWhiteSpace($pub)) { exit 2 }; $pub = $pub.Trim().Replace([string][char]39, ([string][char]39 + [string][char]39)); $lines = @(('$pub = ' + [char]39 + $pub + [char]39), '$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)', 'if ($isAdmin) { $p = Join-Path $env:ProgramData ''ssh\administrators_authorized_keys'' } else { $p = Join-Path $env:USERPROFILE ''.ssh\authorized_keys'' }', '$dir = Split-Path -Parent $p', 'if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }', '$enc = New-Object System.Text.UTF8Encoding($false)', '$exists = $false', 'if (Test-Path -LiteralPath $p) { foreach ($l in [System.IO.File]::ReadAllLines($p, $enc)) { if ($l.Trim() -eq $pub) { $exists = $true; break } } }', 'if (-not $exists) { if ((Test-Path -LiteralPath $p) -and ((Get-Item -LiteralPath $p).Length -gt 0)) { $raw = [System.IO.File]::ReadAllText($p, $enc); if (-not $raw.EndsWith([string][char]10)) { [System.IO.File]::AppendAllText($p, ([string][char]13 + [string][char]10), $enc) } }; [System.IO.File]::AppendAllText($p, ($pub + [string][char]13 + [string][char]10), $enc) }', 'if ($isAdmin) { $null = & icacls.exe $p /inheritance:r /grant ''*S-1-5-32-544:F'' /grant ''*S-1-5-18:F'' 2>&1 } else { $null = & icacls.exe $p /inheritance:r /grant ($env:USERNAME + '':F'') /grant ''*S-1-5-18:F'' 2>&1 }', 'if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }', 'Write-Host (''[SUCCESS] Public key installed: '' + $p)'); $script = $lines -join [char]10; [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($script))" > "%B64_TMP%"
if %errorlevel% neq 0 (
    if exist "%B64_TMP%" del /f /q "%B64_TMP%" >nul 2>&1
    echo [错误] 读取或编码公钥失败，请检查公钥文件: %PUB_PATH%
    pause
    goto :MENU
)
for /f "usebackq delims=" %%B in ("%B64_TMP%") do set "PS_B64=%%B"
if exist "%B64_TMP%" del /f /q "%B64_TMP%" >nul 2>&1
if not defined PS_B64 (
    echo [错误] 生成远程部署指令失败！
    pause
    goto :MENU
)

echo [*] 正在通过 SSH 会话安全注入公钥并修正 ACL 权限...
ssh -p %REMOTE_PORT% -o StrictHostKeyChecking=accept-new %REMOTE_USER%@%REMOTE_HOST% "powershell -NoProfile -ExecutionPolicy Bypass -EncodedCommand !PS_B64!"
set "DEPLOY_RET=%errorlevel%"
chcp 936 >nul 2>&1

echo.
if !DEPLOY_RET! equ 0 (
    echo [√] 部署指令执行完成，正在复验免密握手...
    timeout /t 2 >nul
    call "%~f0" check
    if !errorlevel! equ 0 (
        echo [√ 成功] 互信验证成功！现在已实现 100%% 免密连接。
    ) else (
        echo [!] 公钥已写入，但免密探测未通过，请检查被控端 sshd 服务的配置与权限。
    )
) else (
    echo [× 失败] 部署过程中连接出错，请检查密码或端口。
)

pause
goto :MENU

REM ==============================================================================
REM 子程序：临时修改连接配置
REM ==============================================================================
:DO_CONFIG_EDIT
echo.
echo --------------------------------------------------
echo 当前主机: %REMOTE_HOST%
set "INPUT_HOST="
set /p "INPUT_HOST=请输入新目标 IP (直接回车保持不变): "
if defined INPUT_HOST set "REMOTE_HOST=%INPUT_HOST%"

echo 当前端口: %REMOTE_PORT%
set "INPUT_PORT="
set /p "INPUT_PORT=请输入新 SSH 端口 (直接回车保持不变): "
if defined INPUT_PORT set "REMOTE_PORT=%INPUT_PORT%"

echo 当前用户: %REMOTE_USER%
set "INPUT_USER="
set /p "INPUT_USER=请输入目标管理员用户名 (直接回车保持不变): "
if defined INPUT_USER set "REMOTE_USER=%INPUT_USER%"

echo --------------------------------------------------
echo [提示] 临时参数已更新（如需永久生效请修改 config.bat）。
pause
goto :MENU
