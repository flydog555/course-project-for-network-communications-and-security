#include "pch.h"
#include "Core/ToolkitConfig.h"
#include "Core/EncodingUtils.h"

namespace ui::core
{
    namespace
    {
        constexpr wchar_t const* kModuleFiles[] = {
            L"1_kill_process.bat",
            L"2_clean_temp.bat",
            L"3_hosts_redirect.bat",
            L"4_shutdown.bat",
            L"5_user_manager.bat",
            L"6_arp_bind.bat",
            L"7_net_status.bat",
            L"8_schedule_task.bat",
            L"9_flush_dns.bat",
            L"10_export_process.bat",
            L"11_firewall_guard.bat",
            L"12_proc_net_audit.bat"
        };
    }

    ToolkitConfig::ToolkitConfig()
    {
        m_settings.sshKeyPath = DetectDefaultSshKeyPath();
    }

    bool ToolkitConfig::IsToolkitRoot(std::filesystem::path const& candidate)
    {
        if (candidate.empty())
        {
            return false;
        }
        std::error_code ec;
        bool const hasEntry = std::filesystem::exists(candidate / L"config.bat", ec) ||
                              std::filesystem::exists(candidate / L"main.bat", ec);
        bool const hasModules = std::filesystem::is_directory(candidate / L"modules", ec);
        return hasEntry && hasModules;
    }

    bool ToolkitConfig::AutoLocateRoot()
    {
        auto tryWalkUp = [](std::filesystem::path start, int maxLevels) -> std::filesystem::path
        {
            std::error_code ec;
            auto cur = std::filesystem::weakly_canonical(start, ec);
            if (ec || cur.empty())
            {
                cur = start;
            }
            for (int i = 0; i <= maxLevels && !cur.empty(); ++i)
            {
                if (IsToolkitRoot(cur))
                {
                    return cur;
                }
                if (IsToolkitRoot(cur / L"代码"))
                {
                    return cur / L"代码";
                }
                auto parent = cur.parent_path();
                if (parent == cur)
                {
                    break;
                }
                cur = parent;
            }
            return {};
        };

        wchar_t exeBuf[MAX_PATH * 2]{};
        DWORD const exeLen = ::GetModuleFileNameW(nullptr, exeBuf, static_cast<DWORD>(std::size(exeBuf)));
        std::filesystem::path found;
        if (exeLen > 0)
        {
            found = tryWalkUp(std::filesystem::path(exeBuf).parent_path(), 8);
        }

        if (found.empty())
        {
            wchar_t cwdBuf[MAX_PATH * 2]{};
            DWORD const cwdLen = ::GetCurrentDirectoryW(static_cast<DWORD>(std::size(cwdBuf)), cwdBuf);
            if (cwdLen > 0)
            {
                found = tryWalkUp(std::filesystem::path(cwdBuf), 6);
            }
        }

        if (!found.empty())
        {
            {
                std::lock_guard lock(m_mutex);
                m_settings.rootDir = found;
            }
            LoadFromConfigBat();
            return true;
        }

        return false;
    }

    bool ToolkitConfig::SetRootDir(std::filesystem::path const& dir)
    {
        if (!IsToolkitRoot(dir))
        {
            return false;
        }
        {
            std::lock_guard lock(m_mutex);
            m_settings.rootDir = dir;
        }
        LoadFromConfigBat();
        return true;
    }

    std::wstring ToolkitConfig::ExpandWinVars(std::wstring_view input) const
    {
        if (input.empty())
        {
            return {};
        }
        std::wstring raw(input);
        DWORD needed = ::ExpandEnvironmentStringsW(raw.c_str(), nullptr, 0);
        if (needed == 0)
        {
            return raw;
        }
        std::wstring out(needed, L'\0');
        DWORD written = ::ExpandEnvironmentStringsW(raw.c_str(), out.data(), needed);
        if (written > 0 && written <= needed)
        {
            out.resize(written - 1);
            return out;
        }
        return raw;
    }

    std::wstring ToolkitConfig::DetectDefaultSshKeyPath() const
    {
        std::wstring ed25519 = ExpandWinVars(L"%USERPROFILE%\\.ssh\\id_ed25519");
        std::wstring rsa = ExpandWinVars(L"%USERPROFILE%\\.ssh\\id_rsa");
        std::error_code ec;
        if (!ed25519.empty() && std::filesystem::exists(ed25519, ec))
        {
            return ed25519;
        }
        if (!rsa.empty() && std::filesystem::exists(rsa, ec))
        {
            return rsa;
        }
        return ed25519;
    }

    bool ToolkitConfig::LoadFromConfigBat()
    {
        std::filesystem::path cfgPath;
        {
            std::lock_guard lock(m_mutex);
            if (m_settings.rootDir.empty())
            {
                return false;
            }
            cfgPath = m_settings.rootDir / L"config.bat";
        }

        std::error_code ec;
        if (!std::filesystem::exists(cfgPath, ec))
        {
            return false;
        }

        std::wstring text = ReadTextFileAuto(cfgPath);
        if (text.empty())
        {
            return false;
        }

        ToolkitSettings loaded;
        {
            std::lock_guard lock(m_mutex);
            loaded.rootDir = m_settings.rootDir;
        }

        bool sawEd25519 = false;
        bool sawRsaFallback = false;

        for (auto const& rawLine : SplitLines(text))
        {
            std::wstring line = Trim(rawLine);
            if (line.empty())
            {
                continue;
            }
            std::wstring lower = ToLower(line);
            if (lower.rfind(L"rem", 0) == 0 || lower.rfind(L"@echo", 0) == 0 || lower.rfind(L"::", 0) == 0)
            {
                continue;
            }

            size_t setPos = lower.find(L"set ");
            if (setPos == std::wstring::npos)
            {
                continue;
            }
            std::wstring assign = Trim(line.substr(setPos + 4));
            if (assign.size() >= 2 && assign.front() == L'"' && assign.back() == L'"')
            {
                assign = assign.substr(1, assign.size() - 2);
            }
            size_t eqPos = assign.find(L'=');
            if (eqPos == std::wstring::npos)
            {
                continue;
            }
            std::wstring key = ToLower(Trim(assign.substr(0, eqPos)));
            std::wstring val = Trim(assign.substr(eqPos + 1));
            if (val.size() >= 2 && val.front() == L'"' && val.back() == L'"')
            {
                val = val.substr(1, val.size() - 2);
            }

            if (key == L"remote_host")
            {
                loaded.remoteHost = val;
            }
            else if (key == L"remote_port")
            {
                loaded.remotePort = val;
            }
            else if (key == L"remote_user")
            {
                loaded.remoteUser = val;
            }
            else if (key == L"remote_temp_dir")
            {
                loaded.remoteTempDir = val;
            }
            else if (key == L"default_exec_mode")
            {
                loaded.remoteMode = (val != L"0");
            }
            else if (key == L"ssh_key_path")
            {
                std::wstring expanded = ExpandWinVars(val);
                if (ToLower(val).find(L"id_rsa") != std::wstring::npos && sawEd25519)
                {
                    sawRsaFallback = true;
                    if (!std::filesystem::exists(loaded.sshKeyPath, ec) && std::filesystem::exists(expanded, ec))
                    {
                        loaded.sshKeyPath = expanded;
                    }
                }
                else
                {
                    loaded.sshKeyPath = expanded;
                    if (ToLower(val).find(L"id_ed25519") != std::wstring::npos)
                    {
                        sawEd25519 = true;
                    }
                }
            }
        }

        if (!sawRsaFallback && loaded.sshKeyPath.empty())
        {
            loaded.sshKeyPath = DetectDefaultSshKeyPath();
        }

        std::lock_guard lock(m_mutex);
        m_settings = loaded;
        return true;
    }

    bool ToolkitConfig::SaveToConfigBat()
    {
        ToolkitSettings snap = Settings();
        if (snap.rootDir.empty())
        {
            return false;
        }

        std::filesystem::path cfgPath = snap.rootDir / L"config.bat";
        std::wstring keyForBat = snap.sshKeyPath;
        std::wstring userProfile = ExpandWinVars(L"%USERPROFILE%");
        if (!userProfile.empty() && ToLower(keyForBat).rfind(ToLower(userProfile), 0) == 0)
        {
            keyForBat = L"%USERPROFILE%" + keyForBat.substr(userProfile.size());
        }
        if (keyForBat.empty())
        {
            keyForBat = L"%USERPROFILE%\\.ssh\\id_ed25519";
        }

        std::wostringstream oss;
        oss << L"@echo off\r\n"
            << L"REM ==============================================================================\r\n"
            << L"REM  config.bat\r\n"
            << L"REM  项目全局配置文件：目标主机连接参数与通信配置\r\n"
            << L"REM  说明：各子模块与核心调度器均会自动检测并加载本配置\r\n"
            << L"REM ==============================================================================\r\n\r\n"
            << L"REM 目标主机 IP 地址（或域名/公网映射地址）\r\n"
            << L"set \"REMOTE_HOST=" << snap.remoteHost << L"\"\r\n\r\n"
            << L"REM SSH 服务监听端口（默认 22，如经 FRP/端口映射可按需修改）\r\n"
            << L"set \"REMOTE_PORT=" << snap.remotePort << L"\"\r\n\r\n"
            << L"REM 目标系统管理员登录用户名\r\n"
            << L"set \"REMOTE_USER=" << snap.remoteUser << L"\"\r\n\r\n"
            << L"REM SSH 私钥路径（默认优先使用当前用户 .ssh 下的 id_rsa 或 id_ed25519）\r\n"
            << L"set \"SSH_KEY_PATH=" << keyForBat << L"\"\r\n"
            << L"if not exist \"%SSH_KEY_PATH%\" (\r\n"
            << L"    set \"SSH_KEY_PATH=%USERPROFILE%\\.ssh\\id_rsa\"\r\n"
            << L")\r\n\r\n"
            << L"REM 远程临时工作目录（脚本推送与执行落地路径）\r\n"
            << L"set \"REMOTE_TEMP_DIR=" << snap.remoteTempDir << L"\"\r\n\r\n"
            << L"REM 本地数据报表与日志输出目录\r\n"
            << L"set \"OUTPUT_DIR=%~dp0output\"\r\n"
            << L"set \"REPORT_DIR=%~dp0output\\reports\"\r\n"
            << L"set \"LOG_DIR=%~dp0output\\logs\"\r\n\r\n"
            << L"REM 默认执行模式：1=远程模式 (SSH 推送执行)，0=本地模式 (当前主机执行)\r\n"
            << L"set \"DEFAULT_EXEC_MODE=" << (snap.remoteMode ? L"1" : L"0") << L"\"\r\n";

        return WriteTextFileAnsi(cfgPath, oss.str());
    }

    ToolkitSettings ToolkitConfig::Settings() const
    {
        std::lock_guard lock(m_mutex);
        return m_settings;
    }

    void ToolkitConfig::UpdateSettings(ToolkitSettings const& next)
    {
        std::lock_guard lock(m_mutex);
        m_settings = next;
    }

    void ToolkitConfig::SetRemoteMode(bool remote)
    {
        std::lock_guard lock(m_mutex);
        m_settings.remoteMode = remote;
    }

    bool ToolkitConfig::HasValidRoot() const
    {
        std::lock_guard lock(m_mutex);
        return IsToolkitRoot(m_settings.rootDir);
    }

    bool ToolkitConfig::IsProcessElevated() const
    {
        HANDLE token = nullptr;
        if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token))
        {
            return false;
        }
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        BOOL ok = ::GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
        ::CloseHandle(token);
        return ok && elevation.TokenIsElevated != 0;
    }

    std::filesystem::path ToolkitConfig::ModulePath(std::wstring_view filename) const
    {
        std::lock_guard lock(m_mutex);
        return m_settings.rootDir / L"modules" / filename;
    }

    std::filesystem::path ToolkitConfig::CorePath(std::wstring_view filename) const
    {
        std::lock_guard lock(m_mutex);
        return m_settings.rootDir / L"core" / filename;
    }

    std::filesystem::path ToolkitConfig::MainBatPath() const
    {
        std::lock_guard lock(m_mutex);
        return m_settings.rootDir / L"main.bat";
    }

    std::filesystem::path ToolkitConfig::ConfigBatPath() const
    {
        std::lock_guard lock(m_mutex);
        return m_settings.rootDir / L"config.bat";
    }

    std::filesystem::path ToolkitConfig::ReportsDir() const
    {
        std::lock_guard lock(m_mutex);
        return m_settings.rootDir / L"output" / L"reports";
    }

    std::filesystem::path ToolkitConfig::LogsDir() const
    {
        std::lock_guard lock(m_mutex);
        return m_settings.rootDir / L"output" / L"logs";
    }

    int ToolkitConfig::CountAvailableModules() const
    {
        std::filesystem::path root;
        {
            std::lock_guard lock(m_mutex);
            root = m_settings.rootDir;
        }
        if (root.empty())
        {
            return 0;
        }
        std::error_code ec;
        int count = 0;
        for (auto const* mod : kModuleFiles)
        {
            if (std::filesystem::exists(root / L"modules" / mod, ec))
            {
                ++count;
            }
        }
        return count;
    }

    std::wstring ToolkitConfig::GetSshKeyStatusText() const
    {
        std::wstring keyPath;
        {
            std::lock_guard lock(m_mutex);
            keyPath = m_settings.sshKeyPath;
        }
        std::error_code ec;
        if (!keyPath.empty() && std::filesystem::exists(keyPath, ec))
        {
            bool hasPub = std::filesystem::exists(keyPath + L".pub", ec);
            if (ToLower(keyPath).find(L"ed25519") != std::wstring::npos)
            {
                return hasPub ? L"Ed25519 就绪" : L"Ed25519 (缺公钥)";
            }
            if (ToLower(keyPath).find(L"rsa") != std::wstring::npos)
            {
                return hasPub ? L"RSA 就绪" : L"RSA (缺公钥)";
            }
            return hasPub ? L"私钥/公钥就绪" : L"仅私钥存在";
        }
        return L"未检测到密钥";
    }

    std::wstring ToolkitConfig::ReadPublicKeyContent() const
    {
        std::wstring keyPath;
        {
            std::lock_guard lock(m_mutex);
            keyPath = m_settings.sshKeyPath;
        }
        if (keyPath.empty())
        {
            return {};
        }
        std::filesystem::path pubPath(keyPath + L".pub");
        std::error_code ec;
        if (!std::filesystem::exists(pubPath, ec))
        {
            return {};
        }
        return Trim(ReadTextFileAuto(pubPath));
    }

    std::wstring ToolkitConfig::FormatFileTime(std::filesystem::path const& path)
    {
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (!::GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad))
        {
            return {};
        }
        FILETIME localFt{};
        SYSTEMTIME st{};
        if (!::FileTimeToLocalFileTime(&fad.ftLastWriteTime, &localFt) ||
            !::FileTimeToSystemTime(&localFt, &st))
        {
            return {};
        }
        wchar_t buf[32]{};
        ::swprintf_s(buf, L"%04d-%02d-%02d %02d:%02d:%02d",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        return buf;
    }

    std::vector<ReportEntry> ToolkitConfig::ScanReports() const
    {
        std::filesystem::path dir = ReportsDir();
        std::vector<ReportEntry> list;
        std::error_code ec;
        if (dir.empty() || !std::filesystem::is_directory(dir, ec))
        {
            return list;
        }

        for (auto const& entry : std::filesystem::directory_iterator(dir, ec))
        {
            if (!entry.is_regular_file(ec))
            {
                continue;
            }
            auto path = entry.path();
            std::wstring ext = ToLower(path.extension().wstring());
            if (ext != L".csv" && ext != L".txt")
            {
                continue;
            }

            ReportEntry item;
            item.filename = path.filename().wstring();
            item.fullPath = path;
            item.extension = (ext == L".csv") ? L"CSV" : L"TXT";

            std::wstring lowerName = ToLower(item.filename);
            if (lowerName.find(L"procnetaudit") != std::wstring::npos)
            {
                item.category = L"关联审计";
            }
            else if (lowerName.find(L"netstatus") != std::wstring::npos)
            {
                item.category = L"网络报表";
            }
            else if (lowerName.find(L"process") != std::wstring::npos)
            {
                item.category = L"进程报表";
            }
            else
            {
                item.category = L"其他";
            }

            item.sizeBytes = entry.file_size(ec);
            item.rawWriteTime = entry.last_write_time(ec);
            item.modifiedTimeStr = FormatFileTime(path);
            list.push_back(std::move(item));
        }

        std::sort(list.begin(), list.end(), [](ReportEntry const& a, ReportEntry const& b)
        {
            return a.rawWriteTime > b.rawWriteTime;
        });

        return list;
    }

    void ToolkitConfig::AppendAuditLog(std::wstring const& moduleTitle, int exitCode, std::wstring const& summary)
    {
        ToolkitSettings snap = Settings();
        AuditRecord rec;
        rec.timestamp = NowTimestampString();
        rec.modeText = snap.remoteMode ? L"远程 SSH" : L"本机";
        rec.target = snap.remoteMode ? (snap.remoteUser + L"@" + snap.remoteHost + L":" + snap.remotePort) : L"localhost";
        rec.moduleTitle = moduleTitle;
        rec.exitCode = exitCode;
        rec.summary = summary;

        {
            std::lock_guard lock(m_mutex);
            m_auditHistory.insert(m_auditHistory.begin(), rec);
            if (m_auditHistory.size() > 50)
            {
                m_auditHistory.resize(50);
            }
        }

        if (!snap.rootDir.empty())
        {
            std::filesystem::path logFile = snap.rootDir / L"output" / L"logs" / (L"ui_audit_" + TodayDateCompact() + L".log");
            std::wostringstream line;
            line << L"[" << rec.timestamp << L"] [" << rec.modeText << L" -> " << rec.target << L"] "
                 << rec.moduleTitle << L" | ExitCode=" << rec.exitCode;
            if (!rec.summary.empty())
            {
                line << L" | " << rec.summary;
            }
            line << L"\r\n";
            AppendTextFileUtf8(logFile, line.str());
        }
    }

    std::vector<AuditRecord> ToolkitConfig::AuditHistory() const
    {
        std::lock_guard lock(m_mutex);
        return m_auditHistory;
    }
}
