# 通信安全课程报告 - 远程系统与网络管理工具包

本项目为通信安全课程配套的实用管理工具包，基于 Windows 批处理（Batch）实现对目标主机的远程/本地系统管理、网络监控及安全防护。

## 目录结构

```text
代码/
├── main.bat                  # 主控交互入口（主菜单，负责调度与调用各子模块）
├── config.bat                # 全局配置文件（目标IP、管理员账号、密码、输出路径等）
│
├── core/                     # 核心与公共库脚本
│   ├── check_admin.bat       # UAC 管理员权限检测与自动提权
│   ├── logger.bat            # 统一日志记录器
│   └── remote_auth.bat       # 远程 IPC$/SMB 凭据建立与断开 (net use)
│
├── modules/                  # 10个独立功能模块（每个功能一个 .bat 独立文件）
│   ├── 01_kill_process.bat   # （1）远程关闭指定进程 (taskkill /s)
│   ├── 02_clean_temp.bat     # （2）远程清理系统垃圾文件 (del/rd 清理 Temp 与系统缓存)
│   ├── 03_hosts_redirect.bat # （3）远程屏蔽或重定向某个网站 (修改 hosts 文件)
│   ├── 04_shutdown.bat       # （4）远程关闭/重启计算机 (shutdown /m)
│   ├── 05_user_manager.bat   # （5）远程添加/删除用户 (net user)
│   ├── 06_arp_bind.bat       # （6）“IP-MAC绑定”功能 (netsh / arp -s)
│   ├── 07_net_status.bat     # （7）查看网络状态输出为 TXT 及 CSV 文件 (netstat 解析)
│   ├── 08_schedule_task.bat  # （8）远程指定时间执行某个程序 (schtasks /create)
│   ├── 09_flush_dns.bat      # （9）刷新 DNS 缓存 (ipconfig /flushdns)
│   └── 10_export_process.bat # （10）当前进程状态输出为 TXT 及 CSV 文件 (tasklist /fo)
│
├── output/                   # 存放输出的报表与日志（脚本自动创建）
│   ├── logs/                 # 运行日志
│   └── reports/              # 导出的 TXT/CSV 报表文件
│
└── bin/                      # 外部辅助工具目录（如 PsExec.exe）
```

## 功能清单

1. **远程关闭指定进程**：利用 `taskkill /s` 终止远程进程。
2. **远程清理系统垃圾文件**：挂载远程 administrative share 清理 Temp 临时目录。
3. **远程屏蔽或重定向某个网站**：通过修改远程系统的 `hosts` 文件实现域名解析拦截。
4. **远程关闭计算机**：利用 `shutdown /m` 执行远程定时关机或重启。
5. **远程添加/删除一个用户**：通过安全通道远程调用 `net user` 管理本地账户。
6. **IP-MAC 绑定功能**：利用 `netsh` 或 `arp -s` 进行静态绑定，抵御 ARP 欺骗攻击。
7. **查看网络状态输出为 TXT 及 CSV 文件**：提取 `netstat -ano` 并格式化为标准 CSV。
8. **远程指定时间执行某个程序**：通过 `schtasks` 在目标机配置计划任务。
9. **刷新 DNS 缓存**：执行 `ipconfig /flushdns` 防止 DNS 污染。
10. **当前进程状态输出为 TXT 及 CSV 文件**：导出系统全部进程至易读文本及结构化 CSV。
