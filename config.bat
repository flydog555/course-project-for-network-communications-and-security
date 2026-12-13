@echo off
REM ==============================================================================
REM  config.bat - 全局配置文件
REM  作用：集中存放被控主机连接参数、SSH 密钥路径以及报表/日志目录配置
REM  说明：把配置单独抽出来放在这里，以后换服务器 IP 或端口时不用去改业务脚本；
REM        main.bat、核心调度器和各功能模块都会自动检测并加载本文件。
REM ==============================================================================

REM 目标主机 IP 地址（可以是局域网 IP、公网 IP，或者内网穿透后的服务器地址）
set "REMOTE_HOST=123.56.114.252"

REM SSH 服务监听端口（默认通常是 22，这里因为走了 FRP/端口映射改成了 2322）
set "REMOTE_PORT=2322"

REM 登录目标 Windows 主机使用的管理员用户名
set "REMOTE_USER=Administrator"

REM 本地 SSH 私钥路径：优先使用更安全、效率更高的 Ed25519 算法密钥
REM 如果当前电脑 .ssh 目录下没有 id_ed25519，则自动回退寻找传统的 id_rsa
set "SSH_KEY_PATH=%USERPROFILE%\.ssh\id_ed25519"
if not exist "%SSH_KEY_PATH%" (
    set "SSH_KEY_PATH=%USERPROFILE%\.ssh\id_rsa"
)

REM 远程临时工作目录：远控执行时会把子模块临时上传到目标机的这个目录下运行
set "REMOTE_TEMP_DIR=C:\Windows\Temp"

REM 本地数据报表与日志输出目录
REM 注：%~dp0 表示当前 config.bat 所在的目录路径，用它可以保证无论从哪里启动脚本路径都准确
set "OUTPUT_DIR=%~dp0output"
set "REPORT_DIR=%~dp0output\reports"
set "LOG_DIR=%~dp0output\logs"

REM 默认执行模式开关：1 = 远程模式 (通过 SSH 推送执行)，0 = 本地模式 (在本机直接测试运行)
set "DEFAULT_EXEC_MODE=1"
