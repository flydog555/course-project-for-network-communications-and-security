@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 05：用户账户管理 (5_user_manager.bat)
REM  所属分类：系统与进程安全管理 / 访问控制与身份审计
REM  设计思路：
REM    1. 提供本地用户的增、删、改密、启停与属性审计功能，对应权限最小化原则；
REM    2. 兼容性处理：部分精简版或云服务器关闭了 Workstation 服务，会导致 net user
REM       查询报错，因此查询子功能里设计了 PowerShell(Get-LocalUser) -> CIM -> WMIC
REM       多级自动回退机制；
REM    3. 安全防护：删除当前登录用户前会额外警告，危险操作均需二次确认。
REM ==============================================================================

echo ======================================================
echo           模块 05：用户账户管理 (net user)
echo ======================================================
echo.

REM 检查管理员权限（创建、删除用户或修改密码需要管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，添加/删除用户或修改密码可能需要管理员特权。
    echo.
)

REM 展示模块功能与安全管理说明
echo 本模块用于 Windows 本地用户账户生命周期管理与安全访问控制：
echo   - 规范账户生命周期管理，支持查看系统本地用户与详细安全属性
echo   - 支持创建受限业务账户，并可按需授予管理员组 (Administrators) 权限
echo   - 支持安全删除指定账户、修改用户密码以及一键启用/禁用账户状态
echo.

echo 请选择要执行的操作：
echo   [1] 查看所有本地用户列表 (net user)
echo   [2] 查询指定用户详细信息 (net user [username])
echo   [3] 添加新本地用户 (net user [username] [password] /add)
echo   [4] 删除指定本地用户 (net user [username] /delete)
echo   [5] 修改用户密码 (net user [username] [password])
echo   [6] 启用或禁用用户账户 (net user [username] /active:yes^|no)
echo   [0] 取消操作并返回
echo.

set "OP_MODE="
set /p "OP_MODE=请输入选项编号 (0-6, 默认 1): "
if not defined OP_MODE set "OP_MODE=1"

set "TRIM_MODE=%OP_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

if "!TRIM_MODE!"=="0" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

if "!TRIM_MODE!"=="1" goto :OP_LIST
if "!TRIM_MODE!"=="2" goto :OP_QUERY
if "!TRIM_MODE!"=="3" goto :OP_ADD
if "!TRIM_MODE!"=="4" goto :OP_DELETE
if "!TRIM_MODE!"=="5" goto :OP_CHPASS
if "!TRIM_MODE!"=="6" goto :OP_ACTIVE

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:OP_LIST
echo.
echo [*] 正在获取系统所有本地用户账户列表 ...
echo ------------------------------------------------------

REM 优先使用原生 net user 命令列出本地账户
net user

set "EXIT_CODE=%errorlevel%"
if %EXIT_CODE% neq 0 (
    REM 若目标机未启动 Workstation 服务导致 net user 报错，依次尝试 PowerShell、CIM 和 WMIC 兜底
    echo.
    echo [提示] net user 返回异常 ^(错误码: %EXIT_CODE%^)，可能是目标机未开启 Workstation/NetBIOS 服务。
    echo [*] 正在自动回退至 PowerShell ^(Get-LocalUser^) 获取本地用户列表 ...
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Get-LocalUser | Format-Table Name,Enabled,LastLogon -AutoSize"
    set "EXIT_CODE=!errorlevel!"
    if !EXIT_CODE! neq 0 (
        echo [*] Get-LocalUser 不可用，正在尝试通过 CIM ^(Win32_UserAccount^) 查询 ...
        powershell -NoProfile -ExecutionPolicy Bypass -Command "Get-CimInstance Win32_UserAccount -Filter 'LocalAccount=True' | Format-Table Name,Disabled,Status -AutoSize"
        set "EXIT_CODE=!errorlevel!"
        if !EXIT_CODE! neq 0 (
            echo [*] CIM 回退失败，正在尝试通过 WMIC 查询本地用户 ...
            wmic useraccount where "LocalAccount=True" get Name,Disabled,Status /format:table
            set "EXIT_CODE=!errorlevel!"
        )
    )
)
echo ------------------------------------------------------
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 本地用户列表获取完成。
) else (
    echo [失败] 获取本地用户列表失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_QUERY
echo.
set "TARGET_USER="
set /p "TARGET_USER=请输入要查询的用户名: "
if not defined TARGET_USER (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_USER=%TARGET_USER: =%"
if "%TRIM_USER%"=="" (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

echo.
echo [*] 正在查询用户 [!TRIM_USER!] 的详细账户安全信息 ...
echo ------------------------------------------------------

REM 查询指定用户的账户状态、密码策略、所属组等详细信息
net user "!TRIM_USER!"

set "EXIT_CODE=%errorlevel%"
if %EXIT_CODE% neq 0 (
    REM 同样提供 PowerShell Get-LocalUser 与 CIM 的自动回退查询，提升在各种系统环境下的可用性
    echo.
    echo [提示] net user 查询返回异常 ^(错误码: %EXIT_CODE%^)，正在尝试自动回退至 PowerShell 查询 ...
    powershell -NoProfile -ExecutionPolicy Bypass -Command "Get-LocalUser -Name '!TRIM_USER!' -ErrorAction Stop | Format-List Name,Enabled,FullName,Description,PasswordRequired,LastLogon,SID"
    set "EXIT_CODE=!errorlevel!"
    if !EXIT_CODE! neq 0 (
        echo [*] Get-LocalUser 查询未通过，正在尝试通过 CIM ^(Win32_UserAccount^) 查询 ...
        powershell -NoProfile -ExecutionPolicy Bypass -Command "$u = Get-CimInstance Win32_UserAccount -Filter \"LocalAccount=True AND Name='!TRIM_USER!'\"; if (-not $u) { exit 2 }; $u | Format-List Name,Disabled,FullName,Description,PasswordRequired,SID,Status"
        set "EXIT_CODE=!errorlevel!"
    )
)
echo ------------------------------------------------------
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 用户 [!TRIM_USER!] 详细信息查询完成。
) else (
    echo [失败] 用户 [!TRIM_USER!] 查询未完成，错误码: %EXIT_CODE%
    echo [提示] 请确认用户名称是否存在或检查当前用户查询权限。
)
goto :END_SCRIPT

:OP_ADD
echo.
set "NEW_USER="
set /p "NEW_USER=请输入要创建的新用户名: "
if not defined NEW_USER (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_USER=%NEW_USER: =%"
if "%TRIM_USER%"=="" (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "NEW_PASS="
set /p "NEW_PASS=请输入新用户密码 (留空则默认为无密码): "

REM 遵循最小权限原则：默认仅创建普通受限用户，只有明确输入 Y 才加入管理员组
set "ADD_ADMIN="
echo.
set /p "ADD_ADMIN=是否将该用户加入本地管理员组 (Administrators)？(Y/N, 默认 N): "
if not defined ADD_ADMIN set "ADD_ADMIN=N"
set "TRIM_ADMIN=%ADD_ADMIN: =%"

echo.
echo [*] 正在创建本地用户 [!TRIM_USER!] ...

REM 根据是否填写了密码，分别执行带密码或空密码的 net user /add 命令
set "TRIM_PASS=%NEW_PASS: =%"
if defined NEW_PASS (
    if not "!TRIM_PASS!"=="" (
        net user "!TRIM_USER!" "!NEW_PASS!" /add
    ) else (
        net user "!TRIM_USER!" /add
    )
) else (
    net user "!TRIM_USER!" /add
)

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 本地用户 [!TRIM_USER!] 已成功创建。
    
    REM 若用户选择了授予管理员权限，则调用 net localgroup 将其加入 Administrators 组
    if /i "!TRIM_ADMIN!"=="Y" (
        echo [*] 正在将用户 [!TRIM_USER!] 添加至本地管理员组 ^(Administrators^) ...
        net localgroup administrators "!TRIM_USER!" /add >nul 2>&1
        if !errorlevel! equ 0 (
            echo [成功] 用户 [!TRIM_USER!] 已成功加入 Administrators 组并获得管理员权限。
        ) else (
            echo [警告] 用户已创建，但授予管理员权限失败，请检查组名或权限策略。
        )
    )
) else (
    echo [失败] 创建用户失败，错误码: %EXIT_CODE%
    echo [提示] 请确保当前具备管理员权限，且密码符合系统复杂度策略要求。
)
goto :END_SCRIPT

:OP_DELETE
echo.
set "DEL_USER="
set /p "DEL_USER=请输入要删除的用户名: "
if not defined DEL_USER (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_USER=%DEL_USER: =%"
if "%TRIM_USER%"=="" (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 安全保护：如果待删除的用户名正是当前登录的账户，先发出显著警告防止会话中断
if /i "!TRIM_USER!"=="%USERNAME%" (
    echo.
    echo [警告] 检测到目标账户为当前登录用户 [!TRIM_USER!]！
    echo [警告] 删除当前运行用户将导致会话中断或系统异常！
)

REM 删除账户属于高危操作，必须进行二次确认（默认 N）
echo.
echo [警告] 正在准备删除用户 [!TRIM_USER!]，此操作将永久移除该账户及相关配置！
set "CONFIRM="
set /p "CONFIRM=是否确认删除该用户？(Y/N, 默认 N): "
if not defined CONFIRM set "CONFIRM=N"

set "TRIM_CONFIRM=%CONFIRM: =%"
if /i not "!TRIM_CONFIRM!"=="Y" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

echo.
echo [*] 正在删除本地用户 [!TRIM_USER!] ...

net user "!TRIM_USER!" /delete

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 本地用户 [!TRIM_USER!] 已成功删除。
) else (
    echo [失败] 用户删除未完成，错误码: %EXIT_CODE%
    echo [提示] 请确认用户是否存在且当前运行具备管理员权限。
)
goto :END_SCRIPT

:OP_CHPASS
echo.
set "TARGET_USER="
set /p "TARGET_USER=请输入要修改密码的用户名: "
if not defined TARGET_USER (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_USER=%TARGET_USER: =%"
if "%TRIM_USER%"=="" (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "NEW_PASS="
set /p "NEW_PASS=请输入新密码 (留空则重置为空密码): "

echo.
echo [*] 正在为用户 [!TRIM_USER!] 更新密码 ...

REM 如果未输入新密码，需显式传入空字符串 "" 给 net user
if defined NEW_PASS (
    net user "!TRIM_USER!" "!NEW_PASS!"
) else (
    net user "!TRIM_USER!" ""
)

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 用户 [!TRIM_USER!] 密码已成功更新。
) else (
    echo [失败] 用户密码更新未完成，错误码: %EXIT_CODE%
    echo [提示] 请确认用户是否存在、拥有管理员权限且密码满足安全复杂度策略。
)
goto :END_SCRIPT

:OP_ACTIVE
echo.
set "TARGET_USER="
set /p "TARGET_USER=请输入要修改状态的用户名: "
if not defined TARGET_USER (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_USER=%TARGET_USER: =%"
if "%TRIM_USER%"=="" (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

echo.
echo 请选择账户激活状态：
echo   [1] 启用该账户 (/active:yes, 默认)
echo   [2] 禁用该账户 (/active:no)
echo.

set "ACT_CHOICE="
set /p "ACT_CHOICE=请输入选项编号 (1/2, 默认 1): "
if not defined ACT_CHOICE set "ACT_CHOICE=1"

set "TRIM_ACT=%ACT_CHOICE: =%"
if "%TRIM_ACT%"=="" set "TRIM_ACT=1"

if "!TRIM_ACT!"=="2" (
    set "ACT_FLAG=/active:no"
    set "ACT_NAME=禁用"
) else (
    set "ACT_FLAG=/active:yes"
    set "ACT_NAME=启用"
)

echo.
echo [*] 正在将用户 [!TRIM_USER!] 设置为[!ACT_NAME!]状态 ...

REM 应急响应中常通过 /active:no 临时冻结可疑账户，避免直接删除导致取证线索丢失
net user "!TRIM_USER!" !ACT_FLAG!

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 用户 [!TRIM_USER!] 账户状态已成功更新为 [!ACT_NAME!]。
) else (
    echo [失败] 用户账户状态更新未完成，错误码: %EXIT_CODE%
    echo [提示] 请确认用户是否存在且当前具备管理员特权。
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal & exit /b %EXIT_CODE%
