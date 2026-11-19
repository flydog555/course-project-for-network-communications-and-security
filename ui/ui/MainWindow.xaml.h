#pragma once

#include "MainWindow.g.h"
#include "Core/BatchRunner.h"
#include "Core/ToolkitConfig.h"
#include "Views/AppContext.h"

#include <memory>
#include <string>

namespace winrt::ui::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow() = default;

        void InitializeComponent();

        void OnBackClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnSettingsClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnElevateAdminClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnThemeToggleClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnStopTaskClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnCopyConsoleClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnClearConsoleClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnOpenClassicCmdClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnToggleConsoleClick(
            winrt::Windows::Foundation::IInspectable const& sender,
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);

    private:
        void InitContext();
        void RefreshHeaderStatus();
        void ApplyTheme(bool dark);
        void NavigateToTag(std::wstring const& tag);
        void AppendConsoleText(std::wstring const& chunk);
        void SetConsoleStatus(std::wstring const& status, bool busy, int exitCode);
        void SetConsoleExpanded(bool expanded);
        void ScrollConsoleToBottom();

        ::ui::core::ToolkitConfig m_config;
        ::ui::core::BatchRunner m_runner;
        std::shared_ptr<::ui::views::AppContext> m_ctx;
        std::wstring m_currentTag = L"dashboard";
        std::wstring m_consoleBuffer;
        bool m_isDark = false;
        bool m_consoleExpanded = false;
    };
}

namespace winrt::ui::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
