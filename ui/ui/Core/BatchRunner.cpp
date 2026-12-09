#include "pch.h"
#include "Core/BatchRunner.h"
#include "Core/EncodingUtils.h"

#pragma comment(lib, "Shell32.lib")

namespace ui::core
{
    namespace
    {
        std::wstring QuoteArg(std::wstring_view s)
        {
            std::wstring out = L"\"";
            out.append(s);
            size_t trailingBackslashes = 0;
            for (auto it = s.rbegin(); it != s.rend() && *it == L'\\'; ++it)
            {
                ++trailingBackslashes;
            }
            out.append(trailingBackslashes, L'\\');
            out.push_back(L'"');
            return out;
        }

        std::wstring BuildSshKeyOption(ToolkitSettings const& s)
        {
            if (s.sshKeyPath.empty())
            {
                return {};
            }
            std::error_code ec;
            if (!std::filesystem::exists(s.sshKeyPath, ec))
            {
                return {};
            }
            return L"-i " + QuoteArg(s.sshKeyPath) + L" ";
        }

        void EnsureDirectoryExists(std::filesystem::path const& dir)
        {
            if (dir.empty())
            {
                return;
            }
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
        }

        bool CreateTempFilePath(wchar_t const* prefix, std::wstring& outPath)
        {
            outPath.clear();
            wchar_t tempDir[MAX_PATH]{};
            DWORD const dirLen = ::GetTempPathW(static_cast<DWORD>(std::size(tempDir)), tempDir);
            if (dirLen == 0 || dirLen >= std::size(tempDir))
            {
                return false;
            }
            wchar_t tempFile[MAX_PATH]{};
            if (::GetTempFileNameW(tempDir, prefix, 0, tempFile) == 0)
            {
                return false;
            }
            outPath = tempFile;
            return true;
        }

        bool WriteAllBytes(HANDLE h, std::string_view data)
        {
            size_t offset = 0;
            while (offset < data.size())
            {
                DWORD written = 0;
                DWORD const chunk = static_cast<DWORD>(std::min<size_t>(data.size() - offset, 65536));
                if (!::WriteFile(h, data.data() + offset, chunk, &written, nullptr) || written == 0)
                {
                    return false;
                }
                offset += written;
            }
            return true;
        }

        std::vector<std::wstring> ExtractReportPathsFromOutput(std::wstring const& text)
        {
            std::vector<std::wstring> found;
            for (auto const& rawLine : SplitLines(text))
            {
                for (wchar_t const* marker : { L"文本报表文件:", L"文本台账文件:", L"数据报表文件:" })
                {
                    size_t pos = rawLine.find(marker);
                    if (pos != std::wstring::npos)
                    {
                        std::wstring path = Trim(rawLine.substr(pos + ::wcslen(marker)));
                        if (!path.empty())
                        {
                            found.push_back(std::move(path));
                        }
                    }
                }
            }
            return found;
        }
    }

    BatchRunner::~BatchRunner()
    {
        Cancel();
        JoinWorkerIfNeeded();
    }

    bool BatchRunner::IsRunning() const
    {
        return m_running.load();
    }

    void BatchRunner::JoinWorkerIfNeeded()
    {
        if (m_worker.joinable())
        {
            m_worker.join();
        }
    }

    void BatchRunner::Cancel()
    {
        m_cancelRequested.store(true);
        std::lock_guard lock(m_jobMutex);
        if (m_activeJob != nullptr)
        {
            ::TerminateJobObject(m_activeJob, 1);
        }
    }

    int BatchRunner::RunProcessSync(
        std::wstring const& commandLine,
        std::wstring const& workingDir,
        std::string const& stdinAnsi,
        std::function<void(std::wstring const&)> const& onChunk,
        std::wstring& outFull)
    {
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = nullptr;

        HANDLE stdinFile = INVALID_HANDLE_VALUE;
        HANDLE stdinRead = nullptr;
        HANDLE stdinWrite = nullptr;
        HANDLE stdoutRead = nullptr;
        HANDLE stdoutWrite = nullptr;

        if (!::CreatePipe(&stdoutRead, &stdoutWrite, &sa, 0))
        {
            return -1;
        }
        ::SetHandleInformation(stdoutRead, HANDLE_FLAG_INHERIT, 0);

        // Prefer a seekable temporary file for stdin so cmd.exe's `set /p` can rewind buffered reads
        // across multiple prompts instead of swallowing subsequent lines on a non-seekable pipe.
        std::wstring tempStdinPath;
        if (CreateTempFilePath(L"soi", tempStdinPath))
        {
            HANDLE h = ::CreateFileW(
                tempStdinPath.c_str(),
                GENERIC_READ | GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                &sa,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
                nullptr);
            if (h != INVALID_HANDLE_VALUE)
            {
                LARGE_INTEGER zero{};
                if (WriteAllBytes(h, stdinAnsi) && ::SetFilePointerEx(h, zero, nullptr, FILE_BEGIN))
                {
                    stdinFile = h;
                }
                else
                {
                    ::CloseHandle(h);
                }
            }
            if (stdinFile == INVALID_HANDLE_VALUE)
            {
                ::DeleteFileW(tempStdinPath.c_str());
            }
        }

        if (stdinFile == INVALID_HANDLE_VALUE)
        {
            if (!::CreatePipe(&stdinRead, &stdinWrite, &sa, 0))
            {
                ::CloseHandle(stdoutRead);
                ::CloseHandle(stdoutWrite);
                return -1;
            }
            ::SetHandleInformation(stdinWrite, HANDLE_FLAG_INHERIT, 0);
        }

        HANDLE job = ::CreateJobObjectW(nullptr, nullptr);
        if (job != nullptr)
        {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
            jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            ::SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
        }

        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        si.hStdInput = (stdinFile != INVALID_HANDLE_VALUE) ? stdinFile : stdinRead;
        si.hStdOutput = stdoutWrite;
        si.hStdError = stdoutWrite;

        PROCESS_INFORMATION pi{};
        std::wstring mutableCmd = commandLine;
        wchar_t const* cwdPtr = workingDir.empty() ? nullptr : workingDir.c_str();

        BOOL created = ::CreateProcessW(
            nullptr,
            mutableCmd.data(),
            nullptr,
            nullptr,
            TRUE,
            CREATE_NO_WINDOW | CREATE_SUSPENDED,
            nullptr,
            cwdPtr,
            &si,
            &pi);

        if (stdinFile != INVALID_HANDLE_VALUE)
        {
            ::CloseHandle(stdinFile);
        }
        if (stdinRead != nullptr)
        {
            ::CloseHandle(stdinRead);
        }
        ::CloseHandle(stdoutWrite);

        if (!created)
        {
            if (stdinWrite != nullptr)
            {
                ::CloseHandle(stdinWrite);
            }
            ::CloseHandle(stdoutRead);
            if (job != nullptr)
            {
                ::CloseHandle(job);
            }
            return -1;
        }

        if (job != nullptr)
        {
            ::AssignProcessToJobObject(job, pi.hProcess);
            std::lock_guard lock(m_jobMutex);
            m_activeJob = job;
        }

        ::ResumeThread(pi.hThread);
        ::CloseHandle(pi.hThread);

        if (stdinWrite != nullptr)
        {
            if (!stdinAnsi.empty())
            {
                size_t offset = 0;
                while (offset < stdinAnsi.size() && !m_cancelRequested.load())
                {
                    DWORD written = 0;
                    DWORD const chunk = static_cast<DWORD>(std::min<size_t>(stdinAnsi.size() - offset, 4096));
                    if (!::WriteFile(stdinWrite, stdinAnsi.data() + offset, chunk, &written, nullptr) || written == 0)
                    {
                        break;
                    }
                    offset += written;
                }
            }
            ::CloseHandle(stdinWrite);
        }

        std::string rawBuffer;
        char readBuf[4096]{};
        DWORD bytesRead = 0;

        auto flushPending = [&](bool forceAll)
        {
            if (rawBuffer.empty())
            {
                return;
            }
            size_t cutPos = std::string::npos;
            if (forceAll)
            {
                cutPos = rawBuffer.size();
            }
            else
            {
                size_t nl = rawBuffer.rfind('\n');
                if (nl != std::string::npos)
                {
                    cutPos = nl + 1;
                }
                else if (rawBuffer.size() >= 2048)
                {
                    cutPos = rawBuffer.size();
                }
                else
                {
                    DWORD avail = 0;
                    if (::PeekNamedPipe(stdoutRead, nullptr, 0, nullptr, &avail, nullptr) && avail == 0)
                    {
                        // Flush prompt if ASCII-terminated or safe
                        unsigned char last = static_cast<unsigned char>(rawBuffer.back());
                        if (last < 0x80)
                        {
                            cutPos = rawBuffer.size();
                        }
                    }
                }
            }

            if (cutPos != std::string::npos && cutPos > 0)
            {
                std::wstring decoded = DecodeBytesAuto(std::string_view(rawBuffer.data(), cutPos));
                rawBuffer.erase(0, cutPos);
                if (!decoded.empty())
                {
                    outFull.append(decoded);
                    if (onChunk)
                    {
                        onChunk(decoded);
                    }
                }
            }
        };

        while (::ReadFile(stdoutRead, readBuf, sizeof(readBuf), &bytesRead, nullptr) && bytesRead > 0)
        {
            rawBuffer.append(readBuf, bytesRead);
            flushPending(false);
        }
        flushPending(true);
        ::CloseHandle(stdoutRead);

        ::WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exitCode = 1;
        ::GetExitCodeProcess(pi.hProcess, &exitCode);
        ::CloseHandle(pi.hProcess);

        {
            std::lock_guard lock(m_jobMutex);
            m_activeJob = nullptr;
        }
        if (job != nullptr)
        {
            ::CloseHandle(job);
        }

        if (m_cancelRequested.load())
        {
            return -1;
        }
        return static_cast<int>(exitCode);
    }

    bool BatchRunner::RunModuleAsync(
        ToolkitConfig& config,
        std::wstring const& moduleFileName,
        std::wstring const& displayTitle,
        std::vector<std::wstring> const& stdinLines,
        bool syncReports,
        RunCallbacks callbacks)
    {
        if (m_running.exchange(true))
        {
            return false;
        }
        JoinWorkerIfNeeded();
        m_cancelRequested.store(false);

        ToolkitSettings const snap = config.Settings();
        std::filesystem::path const localBat = config.ModulePath(moduleFileName);
        std::filesystem::path const rootDir = snap.rootDir;
        std::filesystem::path const reportsDir = config.ReportsDir();

        std::wstring joinedStdin;
        for (auto const& line : stdinLines)
        {
            joinedStdin.append(line);
            joinedStdin.append(L"\r\n");
        }
        // Extra newline to satisfy trailing `pause` inside module scripts
        joinedStdin.append(L"\r\n");
        std::string const stdinAnsi = EncodeToAnsi(joinedStdin);

        m_worker = std::thread([this, &config, snap, localBat, rootDir, reportsDir, moduleFileName, displayTitle, stdinAnsi, syncReports, callbacks = std::move(callbacks)]() mutable
        {
            std::wstring fullLog;
            auto emit = [&](std::wstring const& chunk)
            {
                fullLog.append(chunk);
                if (callbacks.onOutput)
                {
                    callbacks.onOutput(chunk);
                }
            };

            std::error_code ec;
            if (rootDir.empty() || !std::filesystem::exists(localBat, ec))
            {
                emit(L"[错误] 未找到模块脚本: " + localBat.wstring() + L"\r\n");
                config.AppendAuditLog(displayTitle, 1, L"脚本文件缺失");
                m_running.store(false);
                if (callbacks.onFinished)
                {
                    callbacks.onFinished(1, fullLog);
                }
                return;
            }

            int finalCode = 1;
            if (!snap.remoteMode)
            {
                emit(L"==============================================================================\r\n");
                emit(L"[本机模式] 正在执行: modules\\" + moduleFileName + L"\r\n");
                emit(L"==============================================================================\r\n");

                std::wstring cmd = L"cmd.exe /c call " + QuoteArg(localBat.wstring());
                std::wstring procOut;
                finalCode = RunProcessSync(cmd, rootDir.wstring(), stdinAnsi, emit, procOut);
            }
            else
            {
                std::wstring const keyOpt = BuildSshKeyOption(snap);
                std::wstring const remoteTarget = snap.remoteUser + L"@" + snap.remoteHost;
                std::wstring const remoteFile = snap.remoteTempDir + L"\\" + moduleFileName;

                emit(L"==============================================================================\r\n");
                emit(L"[远程模式] 目标: " + remoteTarget + L":" + snap.remotePort + L"\r\n");
                emit(L"[步骤 1/3] 正在通过 SCP 推送模块 [" + moduleFileName + L"] 至 " + remoteFile + L" ...\r\n");
                emit(L"==============================================================================\r\n");

                std::wstring scpPushCmd =
                    L"scp " + keyOpt +
                    L"-P " + snap.remotePort +
                    L" -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new " +
                    QuoteArg(localBat.wstring()) + L" " +
                    remoteTarget + L":" + QuoteArg(remoteFile);

                std::wstring step1Out;
                int pushCode = RunProcessSync(scpPushCmd, rootDir.wstring(), "", emit, step1Out);
                if (pushCode != 0 || m_cancelRequested.load())
                {
                    emit(L"\r\n[失败] SCP 推送失败 (退出码 " + std::to_wstring(pushCode) + L")。\r\n");
                    emit(L"[排查提示] 请前往「SSH 互信与连接配置」探测免密连通性并确认公钥已部署。\r\n");
                    finalCode = (pushCode != 0) ? pushCode : 1;
                }
                else
                {
                    emit(L"[√] 推送成功。\r\n\r\n");

                    std::wstring const remoteStdinFile = snap.remoteTempDir + L"\\" + moduleFileName + L".in";
                    bool stdinUploaded = false;
                    if (!stdinAnsi.empty())
                    {
                        std::wstring localStdinPath;
                        if (CreateTempFilePath(L"sri", localStdinPath))
                        {
                            HANDLE hIn = ::CreateFileW(
                                localStdinPath.c_str(),
                                GENERIC_WRITE,
                                0,
                                nullptr,
                                CREATE_ALWAYS,
                                FILE_ATTRIBUTE_TEMPORARY,
                                nullptr);
                            bool wroteOk = false;
                            if (hIn != INVALID_HANDLE_VALUE)
                            {
                                wroteOk = WriteAllBytes(hIn, stdinAnsi);
                                ::CloseHandle(hIn);
                            }

                            if (wroteOk)
                            {
                                std::wstring scpStdinCmd =
                                    L"scp " + keyOpt +
                                    L"-P " + snap.remotePort +
                                    L" -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new " +
                                    QuoteArg(localStdinPath) + L" " +
                                    remoteTarget + L":" + QuoteArg(remoteStdinFile);
                                std::wstring stdinPushOut;
                                if (RunProcessSync(scpStdinCmd, rootDir.wstring(), "", [](std::wstring const&) {}, stdinPushOut) == 0 &&
                                    !m_cancelRequested.load())
                                {
                                    stdinUploaded = true;
                                }
                            }
                            ::DeleteFileW(localStdinPath.c_str());
                        }
                    }

                    if (!m_cancelRequested.load())
                    {
                        emit(L"[步骤 2/3] 正在通过 SSH 远程调用执行 (无 PTY 管道模式) ...\r\n");
                        emit(L"------------------------------------------------------------------------------\r\n");

                        std::wstring remoteCmdInner = stdinUploaded
                            ? (L"cmd.exe /c call " + remoteFile + L" < " + remoteStdinFile)
                            : (L"cmd.exe /c call " + remoteFile);

                        std::wstring sshExecCmd =
                            L"ssh " + keyOpt +
                            L"-p " + snap.remotePort +
                            L" -T -o BatchMode=yes -o ConnectTimeout=10 -o StrictHostKeyChecking=accept-new " +
                            remoteTarget + L" " + QuoteArg(remoteCmdInner);

                        std::wstring step2Out;
                        finalCode = RunProcessSync(sshExecCmd, rootDir.wstring(), stdinUploaded ? std::string{} : stdinAnsi, emit, step2Out);
                        emit(L"\r\n------------------------------------------------------------------------------\r\n");

                        if (!m_cancelRequested.load())
                        {
                            emit(L"[步骤 3/3] 正在无痕清理远程临时脚本 ...\r\n");
                            std::wstring remoteDelTargets = stdinUploaded ? (remoteFile + L" " + remoteStdinFile) : remoteFile;
                            std::wstring sshCleanCmd =
                                L"ssh " + keyOpt +
                                L"-p " + snap.remotePort +
                                L" -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new " +
                                remoteTarget + L" " + QuoteArg(L"del /f /q " + remoteDelTargets + L" >nul 2>&1");
                            std::wstring cleanOut;
                            RunProcessSync(sshCleanCmd, rootDir.wstring(), "", emit, cleanOut);

                            if (syncReports)
                            {
                                EnsureDirectoryExists(reportsDir);
                                emit(L"[*] 正在同步远程生成的报表到本地 output\\reports\\ ...\r\n");

                                auto extracted = ExtractReportPathsFromOutput(step2Out);
                                size_t exactSucceeded = 0;
                                for (auto const& rPath : extracted)
                                {
                                    std::wstring pullExact =
                                        L"scp " + keyOpt +
                                        L"-P " + snap.remotePort +
                                        L" -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new " +
                                        remoteTarget + L":" + QuoteArg(rPath) + L" " +
                                        QuoteArg(reportsDir.wstring());
                                    std::wstring pullOut;
                                    int pullCode = RunProcessSync(pullExact, rootDir.wstring(), "", emit, pullOut);
                                    if (pullCode == 0)
                                    {
                                        ++exactSucceeded;
                                        std::filesystem::path rp(rPath);
                                        emit(L"[√] 已同步远程报表: " + rp.filename().wstring() + L"\r\n");
                                    }
                                    else
                                    {
                                        emit(L"[警告] 远程报表同步失败 (退出码 " + std::to_wstring(pullCode) + L"): " + rPath + L"\r\n");
                                    }
                                }

                                if (extracted.empty() || exactSucceeded < extracted.size())
                                {
                                    for (wchar_t const* pattern : { L"*_Report_*.csv", L"*_Report_*.txt" })
                                    {
                                        std::wstring pullFallback =
                                            L"scp " + keyOpt +
                                            L"-P " + snap.remotePort +
                                            L" -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new " +
                                            remoteTarget + L":" + QuoteArg(snap.remoteTempDir + L"\\" + pattern) + L" " +
                                            QuoteArg(reportsDir.wstring());
                                        std::wstring pullOut;
                                        RunProcessSync(pullFallback, rootDir.wstring(), "", [](std::wstring const&) {}, pullOut);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (m_cancelRequested.load())
            {
                emit(L"\r\n[已中止] 用户已手动终止当前任务。\r\n");
                finalCode = -1;
            }
            else
            {
                emit(L"\r\n[*] 执行结束，退出码: " + std::to_wstring(finalCode) + L"\r\n");
            }

            config.AppendAuditLog(displayTitle, finalCode, moduleFileName);
            m_running.store(false);
            if (callbacks.onFinished)
            {
                callbacks.onFinished(finalCode, fullLog);
            }
        });

        return true;
    }

    bool BatchRunner::RunRawCommandAsync(
        std::wstring const& title,
        std::wstring const& commandLine,
        std::wstring const& workingDir,
        std::string const& stdinAnsi,
        RunCallbacks callbacks)
    {
        if (m_running.exchange(true))
        {
            return false;
        }
        JoinWorkerIfNeeded();
        m_cancelRequested.store(false);

        m_worker = std::thread([this, title, commandLine, workingDir, stdinAnsi, callbacks = std::move(callbacks)]() mutable
        {
            std::wstring fullLog;
            auto emit = [&](std::wstring const& chunk)
            {
                fullLog.append(chunk);
                if (callbacks.onOutput)
                {
                    callbacks.onOutput(chunk);
                }
            };

            if (!title.empty())
            {
                emit(L"==============================================================================\r\n");
                emit(L"[*] " + title + L"\r\n");
                emit(L"==============================================================================\r\n");
            }

            std::wstring cmdOut;
            int code = RunProcessSync(commandLine, workingDir, stdinAnsi, emit, cmdOut);
            if (m_cancelRequested.load())
            {
                emit(L"\r\n[已中止] 命令执行被取消。\r\n");
                code = -1;
            }
            else
            {
                emit(L"\r\n[*] 命令退出码: " + std::to_wstring(code) + L"\r\n");
            }

            m_running.store(false);
            if (callbacks.onFinished)
            {
                callbacks.onFinished(code, fullLog);
            }
        });

        return true;
    }

    bool BatchRunner::LaunchExternalConsole(
        std::wstring const& arguments,
        std::wstring const& workingDir,
        bool runAsAdmin)
    {
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.lpVerb = runAsAdmin ? L"runas" : L"open";
        sei.lpFile = L"cmd.exe";
        sei.lpParameters = arguments.c_str();
        sei.lpDirectory = workingDir.empty() ? nullptr : workingDir.c_str();
        sei.nShow = SW_SHOWNORMAL;
        return ::ShellExecuteExW(&sei) == TRUE;
    }

    bool BatchRunner::RelaunchAsAdministrator(
        DWORD& outError,
        bool& outExitedEarly,
        DWORD& outChildExitCode)
    {
        outError = 0;
        outExitedEarly = false;
        outChildExitCode = 0;

        wchar_t exeBuf[2048]{};
        DWORD const exeLen = ::GetModuleFileNameW(nullptr, exeBuf, static_cast<DWORD>(std::size(exeBuf)));
        if (exeLen == 0 || exeLen >= std::size(exeBuf))
        {
            outError = ::GetLastError();
            return false;
        }

        std::filesystem::path const exePath(exeBuf);
        std::wstring const exePathStr = exePath.wstring();
        std::wstring const exeDir = exePath.parent_path().wstring();

        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_NOASYNC | SEE_MASK_NOCLOSEPROCESS;
        sei.lpVerb = L"runas";
        sei.lpFile = exePathStr.c_str();
        sei.lpDirectory = exeDir.empty() ? nullptr : exeDir.c_str();
        sei.nShow = SW_SHOWNORMAL;

        if (!::ShellExecuteExW(&sei))
        {
            outError = ::GetLastError();
            return false;
        }

        if (sei.hProcess != nullptr)
        {
            DWORD const waitRes = ::WaitForSingleObject(sei.hProcess, 1200);
            if (waitRes == WAIT_OBJECT_0)
            {
                DWORD exitCode = 0;
                ::GetExitCodeProcess(sei.hProcess, &exitCode);
                ::CloseHandle(sei.hProcess);
                outExitedEarly = true;
                outChildExitCode = exitCode;
                return false;
            }
            ::CloseHandle(sei.hProcess);
        }

        return true;
    }

    void BatchRunner::OpenInExplorer(std::filesystem::path const& path, bool selectFile)
    {
        if (path.empty())
        {
            return;
        }
        if (selectFile)
        {
            std::wstring params = L"/select,\"" + path.wstring() + L"\"";
            ::ShellExecuteW(nullptr, L"open", L"explorer.exe", params.c_str(), nullptr, SW_SHOWNORMAL);
        }
        else
        {
            ::ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }

    void BatchRunner::OpenWithShell(std::filesystem::path const& path)
    {
        if (path.empty())
        {
            return;
        }
        ::ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}
