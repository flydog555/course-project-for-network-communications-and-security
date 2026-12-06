@echo off
REM ==============================================================================
REM  config.bat
REM  项目全局配置文件：目标主机连接参数与通信配置
REM  说明：各子模块与核心调度器均会自动检测并加载本配置
REM ==============================================================================

REM 目标主机 IP 地址（或域名/公网映射地址）
set "REMOTE_HOST=123.56.114.252"

REM SSH 服务监听端口（默认 22，如经 FRP/端口映射可按需修改）
set "REMOTE_PORT=2322"

REM 目标系统管理员登录用户名
set "REMOTE_USER=Administrator"

REM SSH 私钥路径（默认优先使用当前用户 .ssh 下的 id_rsa 或 id_ed25519）
set "SSH_KEY_PATH=%USERPROFILE%\.ssh\id_ed25519"
if not exist "%SSH_KEY_PATH%" (
    set "SSH_KEY_PATH=%USERPROFILE%\.ssh\id_rsa"
)

REM 远程临时工作目录（脚本推送与执行落地路径）
set "REMOTE_TEMP_DIR=C:\Windows\Temp"

REM 本地数据报表与日志输出目录
set "OUTPUT_DIR=%~dp0output"
set "REPORT_DIR=%~dp0output\reports"
set "LOG_DIR=%~dp0output\logs"

REM 默认执行模式：1=远程模式 (SSH 推送执行)，0=本地模式 (当前主机执行)
set "DEFAULT_EXEC_MODE=1"
