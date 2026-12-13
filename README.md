# 通信安全运维控制台 — Windows 远程系统与网络管理工具包

本项目为《通信安全课程报告》配套的实用安全运维工具包（当前版本：**V1.0**），采用 **“本地化批处理功能模块 + Agentless SSH 远程调度 + WinUI 3 现代桌面控制台”** 架构，实现对目标 Windows 主机及本机的系统管理、网络监控与安全防护。

---

## 核心特性

- **双端交互入口**：
  - **WinUI 3 桌面控制台（`ui/`）**：基于 C++/WinRT 与 Windows App SDK 构建，支持 Mica 材质、浅色/深色主题切换、UAC 一键提权状态指示、实时命令输出终端、审计报表浏览器及 SSH 互信配置界面。
  - **命令行交互入口（`main.bat`）**：轻量级批处理菜单，支持在远程 SSH 推送模式与本机直接执行模式间一键切换。
- **12 项系统与网络安全模块**：涵盖进程管控、垃圾清理、Hosts 拦截、电源调度、账户管理、ARP 静态防欺骗、网络/进程报表导出（TXT/CSV）、定时任务、DNS 刷新，以及**防火墙动态封禁（模块 11）**与**进程-网络连接 PID 关联审计（模块 12）**。
- **Agentless 无代理远程架构**：基于 OpenSSH（`ssh` / `scp`）实现公钥互信探测、按需推送临时脚本至目标机执行、自动回收 TXT/CSV 审计报表并无痕清理远程临时脚本，无需在被控端常驻第三方代理程序。

---

## 快速开始

### 方式一：直接下载 V1.0 便携版（推荐）

无需配置开发环境，直接前往 GitHub Releases 下载编译好的自包含便携包：

- **Release 页面**：[V1.0 - 通信安全运维控制台 (WinUI 3)](https://github.com/flydog555/course-project-for-network-communications-and-security/releases/tag/v1.0)
- **压缩包下载**：[`SecGuard-WinUI-v1.0-win-x64.zip`](https://github.com/flydog555/course-project-for-network-communications-and-security/releases/download/v1.0/SecGuard-WinUI-v1.0-win-x64.zip)（Windows x64 自包含运行时，无需额外安装 Windows App SDK）

**使用步骤**：
1. 将压缩包完整解压至任意本地目录（请勿单独移动 `ui.exe`，需保留同级运行时 DLL 与上级目录中的 `modules/`、`core/`、`config.bat`）。
2. 双击运行解压目录下的 `ui\ui.exe` 启动 WinUI 3 图形控制台（或运行根目录 `main.bat` 启动命令行菜单）。
3. 涉及本地 UAC 提权、防火墙规则写入、ARP 静态绑定及 Hosts 修改等操作时，建议以管理员身份运行（或在界面右上角点击提权按钮）。

### 方式二：通过源码运行与编译

1. **仅使用命令行版本**：确保本机已启用 Windows OpenSSH 客户端，直接运行 `main.bat` 即可；首次使用远程模式可在主菜单选择 `[A]` 配置 SSH 密钥互信。
2. **编译 WinUI 3 桌面端**：
   - 使用 Visual Studio（支持 C++ 桌面开发与 Windows App SDK / C++/WinRT，参考 `ui/ui/packages.config`）打开解决方案 `ui/ui.slnx`。
   - 还原 NuGet 依赖包后，选择 `Release | x64` 配置进行生成，输出位于 `ui/x64/Release/ui/ui.exe`。

---

## 目录结构

```text
代码/
├── main.bat                    # 命令行主控交互入口（调度 12 个子模块与远程认证中心）
├── config.bat                  # 全局配置文件（目标主机 IP、SSH 端口、用户名、密钥路径与输出目录）
│
├── core/                       # 核心公共库与远程调度引擎
│   ├── check_admin.bat         # UAC 管理员权限检测与自动提权
│   ├── remote_auth.bat         # SSH 密钥对生成、互信探测与公钥部署中心
│   └── remote_exec.bat         # Agentless SSH 远程执行调度器（SCP 推送 -> ssh -t 执行 -> 清理 -> 回传报表）
│
├── modules/                    # 12 个独立业务功能模块（本地优先，支持单测与远程推送复用）
│   ├── 1_kill_process.bat      # （01）关闭指定进程 (taskkill /f)
│   ├── 2_clean_temp.bat        # （02）清理系统垃圾与临时目录 (Temp 缓存清理)
│   ├── 3_hosts_redirect.bat    # （03）屏蔽或重定向指定网站 (hosts 文件管控)
│   ├── 4_shutdown.bat          # （04）关闭/重启计算机或取消关机 (shutdown)
│   ├── 5_user_manager.bat      # （05）本地用户账户增删查管理 (net user)
│   ├── 6_arp_bind.bat          # （06）IP-MAC 静态绑定防 ARP 欺骗 (netsh / arp -s)
│   ├── 7_net_status.bat        # （07）导出网络连接状态至 TXT 与 CSV (netstat -ano 解析)
│   ├── 8_schedule_task.bat     # （08）指定时间执行计划任务 (schtasks)
│   ├── 9_flush_dns.bat         # （09）刷新 DNS 解析缓存 (ipconfig /flushdns)
│   ├── 10_export_process.bat   # （10）导出当前运行进程报表至 TXT 与 CSV (tasklist)
│   ├── 11_firewall_guard.bat   # （11）防火墙动态封禁 IP 与高危端口管控 (netsh advfirewall)
│   └── 12_proc_net_audit.bat   # （12）进程-网络连接 PID 关联审计 (netstat + tasklist 联立导出)
│
├── ui/                         # WinUI 3 (C++/WinRT) 现代图形控制台工程
│   ├── ui.slnx                 # Visual Studio 解决方案文件
│   └── ui/
│       ├── MainWindow.xaml*    # 主窗口框架（顶部导航栏、主题/模式切换、可折叠实时输出终端）
│       ├── Core/               # 批处理调度器 (BatchRunner)、配置读写 (ToolkitConfig)、编码转换
│       └── Views/              # 仪表盘、系统/网络模块页、审计报表浏览器、SSH 配置页
│
└── output/                     # 运行输出目录（自动生成，不纳入版本控制）
    ├── logs/                   # 运行日志
    └── reports/                # 导出的 TXT / CSV 审计报表
```

---

## 12 项功能模块清单

| 编号 | 模块脚本 | 核心功能 | 主要技术 / 命令 | 安全与运维说明 |
| :---: | :--- | :--- | :--- | :--- |
| **01** | `1_kill_process.bat` | 关闭指定进程 | `taskkill /f` | 按进程名或 PID 强行终止可疑进程 |
| **02** | `2_clean_temp.bat` | 清理系统垃圾文件 | `del` / `rd` | 清理系统及用户 `Temp` 临时目录缓存 |
| **03** | `3_hosts_redirect.bat` | 屏蔽或重定向网站 | 修改 `hosts` 文件 | 写入 `0.0.0.0` 或自定义解析规则拦截恶意域名 |
| **04** | `4_shutdown.bat` | 关闭或重启计算机 | `shutdown /s /r /a` | 支持定时关机、重启及撤销待定关机计划 |
| **05** | `5_user_manager.bat` | 账户安全管理 | `net user` / `net localgroup` | 账户查询、新增管理员账户与禁用/删除操作 |
| **06** | `6_arp_bind.bat` | IP-MAC 静态绑定 | `netsh interface ipv4` / `arp -s` | 绑定网关或目标主机 MAC，防范 ARP 欺骗与中间人攻击 |
| **07** | `7_net_status.bat` | 导出网络连接状态 | `netstat -ano` + `for /f` 解析 | 同时生成易读 `.txt` 与结构化 `.csv` 报表 |
| **08** | `8_schedule_task.bat` | 定时执行计划任务 | `schtasks /create` | 自动化定时运维任务下发与管理 |
| **09** | `9_flush_dns.bat` | 刷新 DNS 缓存 | `ipconfig /flushdns` | 清除本地 DNS 投毒或过期解析缓存 |
| **10** | `10_export_process.bat` | 导出运行进程状态 | `tasklist /fo table` & `/fo csv` | 导出系统进程清单为 `.txt` 与 `.csv` 文件 |
| **11** | `11_firewall_guard.bat` | 防火墙封禁与端口管控 | `netsh advfirewall firewall` | 一键封禁可疑外联 IP 及 `445`/`135-139`/`3389` 高危端口，管理 `SecGuard` 规则 |
| **12** | `12_proc_net_audit.bat` | 进程-网络 PID 关联审计 | 联立 `netstat -ano` 与 `tasklist` | 按 PID 关联外联 IP、监听端口与所属进程，导出报表并与模块 01/11 形成应急闭环 |

---

## 远程执行工作原理

1. **配置加载**：通过 `config.bat`（或在 WinUI 3 设置页）配置目标主机 `REMOTE_HOST`、`REMOTE_PORT`、`REMOTE_USER` 与 `SSH_KEY_PATH`。
2. **SSH 互信建立**：`core/remote_auth.bat` 支持本地密钥检测与公钥部署，避免重复输入密码。
3. **无痕推送调度**：在远程模式下，`core/remote_exec.bat` 按序完成：
   - 使用 `scp` 将选定子模块推送至目标机临时目录（默认 `C:\Windows\Temp`）；
   - 通过 `ssh -t` 挂载伪终端执行模块脚本，完整保留交互输入与中文输出；
   - 执行完毕后立即删除目标机临时脚本，并将生成的 `*_Report_*.csv` / `*_Report_*.txt` 自动拉取回本地 `output/reports/`。

---

## 更新日志

### 2026-12-13
- **代码注释完善**：为全部 17 个 `.bat` 批处理脚本补充详细中文注释与设计说明，涵盖 `config.bat`、`main.bat`、`core/` 核心调度认证库及 `modules/` 下 12 项功能模块，重点解释了批处理语法细节（延迟变量扩展、`for /f` 文本解析、八进制时间偏移处理等）与通信安全原理。
- **格式规范化**：修复 `modules/4_shutdown.bat` 的异常换行符（统一为标准 CRLF），所有批处理脚本保持 GBK（CP936）编码。

### V1.0 (2026-12-09)
- **WinUI 3 控制台与新模块**：上线 WinUI 3（C++/WinRT）桌面控制台（`ui/`），新增防火墙动态封禁与高危端口管控（模块 11）和进程-网络连接 PID 关联审计（模块 12），并发布 V1.0 便携版 Release。
