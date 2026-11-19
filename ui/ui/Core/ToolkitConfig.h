#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace ui::core
{
    struct ToolkitSettings
    {
        std::filesystem::path rootDir;
        std::wstring remoteHost = L"127.0.0.1";
        std::wstring remotePort = L"22";
        std::wstring remoteUser = L"Administrator";
        std::wstring sshKeyPath;
        std::wstring remoteTempDir = L"C:\\Windows\\Temp";
        bool remoteMode = true;
    };

    struct ReportEntry
    {
        std::wstring filename;
        std::filesystem::path fullPath;
        std::wstring category;
        std::wstring extension;
        uintmax_t sizeBytes = 0;
        std::wstring modifiedTimeStr;
        std::filesystem::file_time_type rawWriteTime{};
    };

    struct AuditRecord
    {
        std::wstring timestamp;
        std::wstring modeText;
        std::wstring target;
        std::wstring moduleTitle;
        int exitCode = 0;
        std::wstring summary;
    };

    class ToolkitConfig
    {
    public:
        ToolkitConfig();

        bool AutoLocateRoot();
        bool SetRootDir(std::filesystem::path const& dir);
        bool LoadFromConfigBat();
        bool SaveToConfigBat();

        ToolkitSettings Settings() const;
        void UpdateSettings(ToolkitSettings const& next);
        void SetRemoteMode(bool remote);

        bool HasValidRoot() const;
        bool IsProcessElevated() const;

        std::filesystem::path ModulePath(std::wstring_view filename) const;
        std::filesystem::path CorePath(std::wstring_view filename) const;
        std::filesystem::path MainBatPath() const;
        std::filesystem::path ConfigBatPath() const;
        std::filesystem::path ReportsDir() const;
        std::filesystem::path LogsDir() const;

        int CountAvailableModules() const;
        std::wstring ExpandWinVars(std::wstring_view input) const;
        std::wstring DetectDefaultSshKeyPath() const;
        std::wstring GetSshKeyStatusText() const;
        std::wstring ReadPublicKeyContent() const;

        std::vector<ReportEntry> ScanReports() const;

        void AppendAuditLog(std::wstring const& moduleTitle, int exitCode, std::wstring const& summary);
        std::vector<AuditRecord> AuditHistory() const;

    private:
        static bool IsToolkitRoot(std::filesystem::path const& candidate);
        static std::wstring FormatFileTime(std::filesystem::path const& path);

        mutable std::mutex m_mutex;
        ToolkitSettings m_settings;
        std::vector<AuditRecord> m_auditHistory;
    };
}
