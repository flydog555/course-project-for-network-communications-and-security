@echo off
setlocal enabledelayedexpansion

echo ======================================================
echo           模块 05：用户账户管理 (net user)
echo ======================================================
echo.

REM 检查管理员权限（添加、删除用户或修改用户权限需管理员权限）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，添加/删除用户或修改密码可能需要管理员特权。
    echo.
)

REM 提示功能作用与通信安全管理价值
echo 本模块用于 Windows 本地用户账户生命周期管理与安全访问控制：
echo   - 规范账户生命周期管理，支持查看系统本地用户与详细安全属性
echo   - 支持创建受限业务账户，并可按需授予管理员组 (Administrators) 权限
echo   - 支持安全删除指定账户、修改用户密码以及一键启用/禁用账户状态
echo.

REM 显示操作选项并接收用户选择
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

REM 执行 net user 命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
net user

set "EXIT_CODE=%errorlevel%"
if %EXIT_CODE% neq 0 (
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

REM 校验去除空格后是否为空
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

REM 执行 net user 查询命令（姿势 B 规范：由调度器推送至目标机，脚本内仅执行本地逻辑）
net user "!TRIM_USER!"

set "EXIT_CODE=%errorlevel%"
if %EXIT_CODE% neq 0 (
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

REM 校验去除空格后是否为空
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

set "ADD_ADMIN="
echo.
set /p "ADD_ADMIN=是否将该用户加入本地管理员组 (Administrators)？(Y/N, 默认 N): "
if not defined ADD_ADMIN set "ADD_ADMIN=N"
set "TRIM_ADMIN=%ADD_ADMIN: =%"

echo.
echo [*] 正在创建本地用户 [!TRIM_USER!] ...

REM 执行 net user 添加命令（由调度器推送至目标机，脚本内仅执行本地逻辑）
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
    
    REM 检查是否需要授予管理员权限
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

REM 校验去除空格后是否为空
set "TRIM_USER=%DEL_USER: =%"
if "%TRIM_USER%"=="" (
    echo.
    echo [错误] 用户名输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 安全保护：防止误删当前正在登录的账户
if /i "!TRIM_USER!"=="%USERNAME%" (
    echo.
    echo [警告] 检测到目标账户为当前登录用户 [!TRIM_USER!]！
    echo [警告] 删除当前运行用户将导致会话中断或系统异常！
)

REM 危险操作二次确认
echo.
echo [警告] 正在准备删除用户 [!TRIM_USER!]，此操作将永久移除该账户及相关配置！
set "CONFIRM="
set /p "CONFIRM=是否确认删除该用户？(Y/N, 默认 N): "
if not defined CONFIRM set "CONFIRM=N"

REM 校验去除空格后是否确认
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

REM 执行 net user 删除命令（由调度器推送至目标机，脚本内仅执行本地逻辑）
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

REM 校验去除空格后是否为空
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

REM 执行 net user 密码修改命令（由调度器推送至目标机，脚本内仅执行本地逻辑）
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

REM 校验去除空格后是否为空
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

REM 校验去除空格后的选项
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

REM 执行 net user 状态切换命令（由调度器推送至目标机，脚本内仅执行本地逻辑）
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
endlocal
exit /b %EXIT_CODE%
