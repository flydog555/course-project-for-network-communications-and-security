#pragma once

#include "Core/ToolkitConfig.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ui::core
{
    struct RunCallbacks
    {
        std::function<void(std::wstring const&)> onOutput;
        std::function<void(int exitCode, std::wstring const& fullOutput)> onFinished;
    };

    class BatchRunner
    {
    public:
        BatchRunner() = default;
        ~BatchRunner();

        BatchRunner(BatchRunner const&) = delete;
        BatchRunner& operator=(BatchRunner const&) = delete;

        bool IsRunning() const;
        void Cancel();

        bool RunModuleAsync(
            ToolkitConfig& config,
            std::wstring const& moduleFileName,
            std::wstring const& displayTitle,
            std::vector<std::wstring> const& stdinLines,
            bool syncReports,
            RunCallbacks callbacks);

        bool RunRawCommandAsync(
            std::wstring const& title,
            std::wstring const& commandLine,
            std::wstring const& workingDir,
            std::string const& stdinAnsi,
            RunCallbacks callbacks);

        static bool LaunchExternalConsole(
            std::wstring const& arguments,
            std::wstring const& workingDir,
            bool runAsAdmin = false);

        static bool RelaunchAsAdministrator(
            DWORD& outError,
            bool& outExitedEarly,
            DWORD& outChildExitCode);

        static void OpenInExplorer(std::filesystem::path const& path, bool selectFile = false);
        static void OpenWithShell(std::filesystem::path const& path);

    private:
        int RunProcessSync(
            std::wstring const& commandLine,
            std::wstring const& workingDir,
            std::string const& stdinAnsi,
            std::function<void(std::wstring const&)> const& onChunk,
            std::wstring& outFull);

        void JoinWorkerIfNeeded();

        std::atomic<bool> m_running{ false };
        std::atomic<bool> m_cancelRequested{ false };
        mutable std::mutex m_jobMutex;
        HANDLE m_activeJob = nullptr;
        std::thread m_worker;
    };
}
