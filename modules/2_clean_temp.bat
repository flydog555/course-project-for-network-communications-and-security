@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 02：清理系统垃圾文件 (2_clean_temp.bat)
REM  所属分类：系统与进程安全管理
REM  设计思路与注意事项：
REM    1. 远程推送模式（姿势 B）会把本脚本临时放到目标机的 C:\Windows\Temp 下运行；
REM    2. 因此清理 Temp 目录时必须先记录自身文件名（SELF_NAME），遍历时跳过自己，
REM       否则脚本跑到一半把自己删掉会导致后续命令异常；
REM    3. 系统或其它软件正在占用的临时文件无法删除，通过 >nul 2>&1 安全忽略即可。
REM ==============================================================================

echo ======================================================
echo           模块 02：清理系统垃圾文件 (del/rd)
echo ======================================================
echo.

REM %~f0 表示当前脚本的完整路径，%~nx0 表示纯文件名+扩展名，用于在清理时保护脚本自身
set "SELF_FILE=%~f0"
set "SELF_NAME=%~nx0"

REM 用 net session 检测管理员权限（清理 SystemRoot\Temp 等系统目录需要管理员特权）
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [提示] 当前未以管理员权限运行，部分系统级垃圾文件可能无法清理。
    echo.
)

REM 告知用户待清理的目录范围（在 echo 中输出百分号需要写成两个 %%）
echo 本模块将清理以下系统临时与垃圾文件：
echo   - 当前用户临时目录 (%%TEMP%%)
echo   - 系统核心临时目录 (%%SystemRoot%%\Temp)
echo   - 系统运行日志与临时残留 (*.tmp / *.log)
echo.

set "CONFIRM="
set /p "CONFIRM=是否确认开始清理系统垃圾文件？(Y/N, 默认 Y): "
if not defined CONFIRM set "CONFIRM=Y"

REM 去掉输入空格后判断是否为 N（/i 表示忽略大小写）
set "TRIM_CONFIRM=%CONFIRM: =%"
if /i "!TRIM_CONFIRM!"=="N" (
    echo.
    echo [*] 操作已取消。
    pause
    endlocal
    exit /b 0
)

echo.
echo [*] 正在开始清理系统垃圾与临时文件 ...

REM 开始执行本地清理逻辑（远程模式下由调度器推送到目标机执行）
set "EXIT_CODE=0"

REM 1. 清理当前用户临时目录（dir /b /a:-d 仅列出非目录的纯文件名）
if defined TEMP (
    echo [*] 正在清理用户临时目录 [!TEMP!] ...
    for /f "delims=" %%f in ('dir /b /a:-d "%TEMP%" 2^>nul') do (
        REM 跳过正在运行的脚本自身，防止误删
        if /i not "%%f"=="!SELF_NAME!" (
            del /f /q /a "%TEMP%\%%f" >nul 2>&1
        )
    )
    REM for /d 遍历并递归删除子文件夹（/s 删除目录树，/q 安静模式不询问确认）
    for /d %%p in ("%TEMP%\*") do rd /s /q "%%p" >nul 2>&1
)

REM 2. 清理系统核心临时目录（同样需要判断并跳过正在执行的脚本自身）
if defined SystemRoot (
    echo [*] 正在清理系统核心临时目录 [!SystemRoot!\Temp] ...
    for /f "delims=" %%f in ('dir /b /a:-d "%SystemRoot%\Temp" 2^>nul') do (
        if /i not "%%f"=="!SELF_NAME!" (
            del /f /q /a "%SystemRoot%\Temp\%%f" >nul 2>&1
        )
    )
    for /d %%p in ("%SystemRoot%\Temp\*") do rd /s /q "%%p" >nul 2>&1
)

REM 3. 清理 Windows 系统根目录下的临时缓存与旧日志文件
if defined SystemRoot (
    echo [*] 正在清理系统根日志与临时缓存文件 ...
    del /f /q "%SystemRoot%\*.tmp" >nul 2>&1
    del /f /q "%SystemRoot%\*.log" >nul 2>&1
)

set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 系统垃圾文件清理已顺利完成。
    echo [说明] 正在被系统或程序占用的文件已自动安全跳过。
) else (
    echo [失败] 清理过程存在异常，错误码: %EXIT_CODE%
)

pause
endlocal & exit /b %EXIT_CODE%
