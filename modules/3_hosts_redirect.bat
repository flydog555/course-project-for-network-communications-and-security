@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 03：屏蔽或重定向网站 (3_hosts_redirect.bat)
REM  所属分类：系统与进程安全管理 / 网络访问控制
REM  安全原理说明：
REM    Windows 在解析域名时会优先查询本地 hosts 文件，其次才请求外部 DNS 服务器。
REM    1. 将恶意网站或广告域名映射到 0.0.0.0，即可实现本地拦截屏蔽；
REM    2. 将特定域名映射到指定内网 IP，可用于安全测试或内部服务重定向；
REM    3. 为防止误改系统文件，首次修改前会自动备份为 hosts.bak 支持一键还原。
REM ==============================================================================

echo ======================================================
echo           模块 03：屏蔽或重定向网站 (hosts)
echo ======================================================
echo.

REM 修改系统目录下的 hosts 文件属于高权限操作，先校验管理员权限
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [错误] 当前未以管理员权限运行，无法修改 hosts 文件！
    echo [提示] 修改系统 hosts 文件需要管理员权限，请右键选择“以管理员身份运行”。
    echo.
    pause
    endlocal
    exit /b 1
)

REM 定义系统 hosts 路径以及初始备份文件路径
set "HOSTS_FILE=%SystemRoot%\System32\drivers\etc\hosts"
set "BAK_FILE=%SystemRoot%\System32\drivers\etc\hosts.bak"

REM 确认 hosts 文件存在后再继续
if not exist "!HOSTS_FILE!" (
    echo [错误] 未找到系统 hosts 文件: !HOSTS_FILE!
    pause
    endlocal
    exit /b 1
)

REM 展示功能子菜单
echo 请选择要执行的操作：
echo   [1] 添加或更新网站屏蔽/重定向 (默认)
echo   [2] 查看当前 hosts 屏蔽与重定向条目
echo   [3] 移除指定域名的重定向规则
echo   [4] 还原 hosts 初始备份文件
echo.

set "OP_MODE="
set /p "OP_MODE=请输入选项编号 (1-4, 默认 1): "
if not defined OP_MODE set "OP_MODE=1"

REM 去除输入中的空格，直接回车或全空格则默认选 1
set "TRIM_MODE=%OP_MODE: =%"
if "%TRIM_MODE%"=="" set "TRIM_MODE=1"

if "!TRIM_MODE!"=="1" goto :OP_ADD
if "!TRIM_MODE!"=="2" goto :OP_VIEW
if "!TRIM_MODE!"=="3" goto :OP_REMOVE
if "!TRIM_MODE!"=="4" goto :OP_RESTORE

echo.
echo [错误] 无效的选项编号: !TRIM_MODE!
pause
endlocal
exit /b 1

:OP_ADD
echo.
set "TARGET_DOMAIN="
set /p "TARGET_DOMAIN=请输入要屏蔽或重定向的域名 (如 www.example.com): "
if not defined TARGET_DOMAIN (
    echo.
    echo [错误] 域名输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 去掉域名中的空格并做二次判空
set "TRIM_DOMAIN=%TARGET_DOMAIN: =%"
if "%TRIM_DOMAIN%"=="" (
    echo.
    echo [错误] 域名输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 对输入做规范化处理：如果用户输入了完整网址（带 http://、https:// 或末尾 /），自动剥离只保留纯域名
set "TRIM_DOMAIN=!TRIM_DOMAIN:http://=!"
set "TRIM_DOMAIN=!TRIM_DOMAIN:https://=!"
if "!TRIM_DOMAIN:~-1!"=="/" set "TRIM_DOMAIN=!TRIM_DOMAIN:~0,-1!"

set "REDIRECT_IP="
set /p "REDIRECT_IP=请输入重定向目标 IP (默认 0.0.0.0 即直接屏蔽): "
if not defined REDIRECT_IP set "REDIRECT_IP=0.0.0.0"

set "TRIM_IP=%REDIRECT_IP: =%"
if "%TRIM_IP%"=="" set "TRIM_IP=0.0.0.0"

echo.
echo [*] 目标域名: [!TRIM_DOMAIN!]
echo [*] 重定向 IP: [!TRIM_IP!]
echo.

REM 如果还没有初始备份文件，先保存一份原始 hosts 副本，避免后续无法恢复
if not exist "!BAK_FILE!" (
    copy /y "!HOSTS_FILE!" "!BAK_FILE!" >nul 2>&1
    echo [*] 已创建 hosts 初始备份文件: !BAK_FILE!
)

echo [*] 正在更新 hosts 文件规则 ...

REM 更新策略：不能直接向原文件覆盖写入（边读边写会清空文件），所以先写入临时文件再替换原文件
set "TEMP_HOSTS=%TEMP%\hosts_temp_%random%.txt"

REM 用 findstr /v 剔除包含该域名的旧记录（实现覆盖更新效果，避免同一域名出现多条冲突规则）
findstr /i /v /c:"!TRIM_DOMAIN!" "!HOSTS_FILE!" > "!TEMP_HOSTS!" 2>nul
REM 注意重定向符 >> 前面不能留多余空格，避免行尾多出空白字符
echo !TRIM_IP! !TRIM_DOMAIN!>> "!TEMP_HOSTS!"

copy /y "!TEMP_HOSTS!" "!HOSTS_FILE!" >nul 2>&1
set "EXIT_CODE=%errorlevel%"

if exist "!TEMP_HOSTS!" del /f /q "!TEMP_HOSTS!" >nul 2>&1

REM 修改 hosts 后必须刷新本地 DNS 缓存，否则系统或浏览器仍会命中旧的缓存记录
echo [*] 正在刷新本地 DNS 解析缓存 ...
ipconfig /flushdns >nul 2>&1

echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 网站重定向规则已成功配置并生效。
    echo [配置] !TRIM_IP! -^> !TRIM_DOMAIN!
    echo [说明] 已自动刷新 DNS 解析缓存，可通过 ping !TRIM_DOMAIN! 验证重定向效果。
) else (
    echo [失败] 写入 hosts 文件失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_VIEW
echo.
echo [*] 正在读取 hosts 文件中的重定向与自定义解析条目 ...
echo ------------------------------------------------------
set "RULE_COUNT=0"
REM 逐行读取 hosts，tokens=1,2* 取出第 1 列(IP)和第 2 列(域名)；for /f 默认会跳过空行和分号行，这里再手动过滤 # 注释行
for /f "usebackq tokens=1,2*" %%a in ("!HOSTS_FILE!") do (
    set "col1=%%a"
    set "col2=%%b"
    set "IS_IP=0"
    REM 判断第一列是否包含 IPv4 点号或 IPv6 冒号
    if not "!col1:.=!"=="!col1!" set "IS_IP=1"
    if not "!col1::=!"=="!col1!" set "IS_IP=1"
    if "!IS_IP!"=="1" (
        REM 提取首字符判断是否为数字或冒号，从而排除以 # 开头的注释行
        set "FIRST_CHAR=!col1:~0,1!"
        set "VALID_START=0"
        for %%d in (0 1 2 3 4 5 6 7 8 9 :) do (
            if "!FIRST_CHAR!"=="%%d" set "VALID_START=1"
        )
        if "!VALID_START!"=="1" if not "!col2!"=="" (
            set /a RULE_COUNT+=1
            echo   [!RULE_COUNT!] %%a -^> %%b
        )
    )
)
if !RULE_COUNT! equ 0 (
    echo [提示] 当前 hosts 文件中暂无生效的自定义重定向规则。
) else (
    echo ------------------------------------------------------
    echo [*] 共检索到 !RULE_COUNT! 条有效规则。
)
echo ------------------------------------------------------
set "EXIT_CODE=0"
goto :END_SCRIPT

:OP_REMOVE
echo.
set "TARGET_DOMAIN="
set /p "TARGET_DOMAIN=请输入要移除重定向规则的域名 (如 www.example.com): "
if not defined TARGET_DOMAIN (
    echo.
    echo [错误] 域名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_DOMAIN=%TARGET_DOMAIN: =%"
if "%TRIM_DOMAIN%"=="" (
    echo.
    echo [错误] 域名输入不能为空！
    pause
    endlocal
    exit /b 1
)

set "TRIM_DOMAIN=!TRIM_DOMAIN:http://=!"
set "TRIM_DOMAIN=!TRIM_DOMAIN:https://=!"
if "!TRIM_DOMAIN:~-1!"=="/" set "TRIM_DOMAIN=!TRIM_DOMAIN:~0,-1!"

REM 先查找 hosts 中是否确实存在该域名，没有的话直接提示返回
findstr /i /c:"!TRIM_DOMAIN!" "!HOSTS_FILE!" >nul 2>&1
if %errorlevel% neq 0 (
    echo.
    echo [提示] hosts 文件中未找到包含 [!TRIM_DOMAIN!] 的解析规则，无需删除。
    set "EXIT_CODE=0"
    goto :END_SCRIPT
)

echo.
echo [*] 正在从 hosts 中移除域名 [!TRIM_DOMAIN!] 的相关规则 ...

REM 同样借助临时文件过滤掉目标域名所在行，再写回原文件
set "TEMP_HOSTS=%TEMP%\hosts_temp_%random%.txt"
findstr /i /v /c:"!TRIM_DOMAIN!" "!HOSTS_FILE!" > "!TEMP_HOSTS!" 2>nul
copy /y "!TEMP_HOSTS!" "!HOSTS_FILE!" >nul 2>&1
set "EXIT_CODE=%errorlevel%"

if exist "!TEMP_HOSTS!" del /f /q "!TEMP_HOSTS!" >nul 2>&1

REM 刷新 DNS 缓存使规则移除立即生效
echo [*] 正在刷新本地 DNS 解析缓存 ...
ipconfig /flushdns >nul 2>&1

echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 已成功移除域名 [!TRIM_DOMAIN!] 的重定向规则。
) else (
    echo [失败] 移除规则失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:OP_RESTORE
echo.
if not exist "!BAK_FILE!" (
    echo [错误] 未找到 hosts 备份文件 (!BAK_FILE!)，无法执行还原！
    pause
    endlocal
    exit /b 1
)

echo [*] 正在从备份恢复 hosts 文件 ...
copy /y "!BAK_FILE!" "!HOSTS_FILE!" >nul 2>&1
set "EXIT_CODE=%errorlevel%"

REM 还原后同样刷新 DNS 缓存
echo [*] 正在刷新本地 DNS 解析缓存 ...
ipconfig /flushdns >nul 2>&1

echo.
if %EXIT_CODE% equ 0 (
    echo [成功] hosts 文件已成功从备份恢复，并已刷新 DNS 缓存。
) else (
    echo [失败] 恢复 hosts 文件失败，错误码: %EXIT_CODE%
)
goto :END_SCRIPT

:END_SCRIPT
pause
endlocal & exit /b %EXIT_CODE%
