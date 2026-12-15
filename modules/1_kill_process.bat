@echo off
REM 关闭命令回显，使控制台只输出菜单和提示信息
REM 开启 setlocal 隔离局部变量（防止污染主菜单），同时启用延迟变量扩展以支持在判断/循环中用 !变量! 取实时值
setlocal enabledelayedexpansion

REM ==============================================================================
REM  模块 01：关闭指定进程 (1_kill_process.bat)
REM  所属分类：系统与进程安全管理
REM  实现思路：
REM    1. 接收用户输入的进程名（如 notepad.exe）或进程号 PID（如 1234）
REM    2. 对输入内容进行去空格校验，并自动判断属于“纯数字 PID”还是“进程映像名”
REM    3. 拼接对应的 taskkill 参数执行强制终止，最后返回执行结果码
REM  注：本脚本只实现本地执行逻辑，远程运行时由 core\remote_exec.bat 推送到目标机执行
REM ==============================================================================

echo ======================================================
echo           模块 01：关闭指定进程 (taskkill)
echo ======================================================
echo.

REM 先清空变量，防止之前运行残留的值影响本次判断
set "TARGET_PROC="
set /p "TARGET_PROC=请输入要关闭的进程名或 PID (如 notepad.exe 或 1234): "
if not defined TARGET_PROC (
    echo [错误] 输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 把输入里的空格去掉后再检查一遍，防止只输入了几个空格绕过非空判断
set "TRIM_PROC=%TARGET_PROC: =%"
if "%TRIM_PROC%"=="" (
    echo [错误] 输入不能为空！
    pause
    endlocal
    exit /b 1
)

REM 批处理技巧：利用 delims=0123456789 判断输入是否为纯数字（PID）
REM 原理：把数字 0-9 全部当作分隔符去切分字符串；若全是数字则切完无剩余字符，for 循环体不会执行，IS_NUM 保持为 1
set "IS_NUM=1"
for /f "delims=0123456789" %%i in ("!TRIM_PROC!") do set "IS_NUM=0"

REM taskkill 针对 PID 和进程映像名使用的参数不同，这里按判断结果分别拼接
if "!IS_NUM!"=="1" (
    set "KILL_ARG=/pid !TRIM_PROC!"
) else (
    set "KILL_ARG=/im !TRIM_PROC!"
)

echo.
echo [*] 正在终止进程 [!TRIM_PROC!] ...

REM /f 表示强制结束进程，遇到无响应或常驻后台的异常进程时需要加上该参数
taskkill !KILL_ARG! /f

REM 先将 errorlevel 保存到变量中，避免后面的 echo 或 if 语句把系统返回码覆盖掉
set "EXIT_CODE=%errorlevel%"
echo.
if %EXIT_CODE% equ 0 (
    echo [成功] 进程已成功终止。
) else (
    echo [失败] 进程终止未完成，错误码: %EXIT_CODE%
)

pause
REM 释放局部变量并仅退出当前子脚本（注意必须用 exit /b，若直接写 exit 会把主菜单窗口一起关闭）
endlocal & exit /b %EXIT_CODE%
