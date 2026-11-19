#pragma once

#include "Core/BatchRunner.h"
#include "Core/ToolkitConfig.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ui::views
{
    struct AppContext
    {
        core::ToolkitConfig* config = nullptr;
        core::BatchRunner* runner = nullptr;
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher{ nullptr };

        std::function<winrt::Microsoft::UI::Xaml::XamlRoot()> xamlRoot;
        std::function<winrt::Microsoft::UI::Xaml::ElementTheme()> currentTheme;
        std::function<void(std::wstring const& tag)> navigateTo;
        std::function<void()> refreshHeaderStatus;

        std::function<void(std::wstring const& text)> appendConsole;
        std::function<void(std::wstring const& status, bool busy, int exitCode)> setConsoleStatus;
        std::function<void()> clearConsole;

        std::function<void(
            std::wstring const& moduleFileName,
            std::wstring const& displayTitle,
            std::vector<std::wstring> const& stdinLines,
            bool syncReports,
            std::function<void(int exitCode, std::wstring const& fullOutput)> onDone)> runModule;

        std::function<void(
            std::wstring const& title,
            std::wstring const& commandLine,
            std::wstring const& workingDir,
            std::string const& stdinAnsi,
            std::function<void(int exitCode, std::wstring const& fullOutput)> onDone)> runRawCommand;

        std::function<void(std::wstring const& moduleFileName, bool asAdmin)> launchExternalModule;

        std::function<winrt::Windows::Foundation::IAsyncOperation<bool>(
            std::wstring title,
            std::wstring message,
            std::wstring confirmText,
            bool isDanger)> showConfirmDialog;
    };
}
