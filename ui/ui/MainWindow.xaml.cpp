#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Views/DashboardView.h"
#include "Views/NetworkModulesView.h"
#include "Views/ReportsView.h"
#include "Views/SshConfigView.h"
#include "Views/SystemModulesView.h"
#include "Views/UiFactory.h"

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;

namespace app_core = ::ui::core;
namespace app_views = ::ui::views;

namespace winrt::ui::implementation
{
    namespace
    {
        ScrollViewer FindScrollViewerDescendant(DependencyObject const& root)
        {
            if (root == nullptr)
            {
                return nullptr;
            }
            int32_t const count = VisualTreeHelper::GetChildrenCount(root);
            for (int32_t i = 0; i < count; ++i)
            {
                auto child = VisualTreeHelper::GetChild(root, i);
                if (auto sv = child.try_as<ScrollViewer>())
                {
                    return sv;
                }
                if (auto nested = FindScrollViewerDescendant(child))
                {
                    return nested;
                }
            }
            return nullptr;
        }

        std::wstring SubPageDisplayName(std::wstring const& tag)
        {
            if (tag == L"mod01")       return L"01 · 进程终止管理";
            if (tag == L"mod02")       return L"02 · 系统垃圾清理";
            if (tag == L"mod03")       return L"03 · 网站屏蔽重定向";
            if (tag == L"mod04")       return L"04 · 远程电源调度";
            if (tag == L"mod05")       return L"05 · 本地账户安全管理";
            if (tag == L"mod06")       return L"06 · ARP 静态绑定";
            if (tag == L"mod07")       return L"07 · 网络连接审计";
            if (tag == L"mod08")       return L"08 · 定时计划任务调度";
            if (tag == L"mod09")       return L"09 · DNS 缓存管理";
            if (tag == L"mod10")       return L"10 · 进程状态报表";
            if (tag == L"mod11")       return L"11 · 防火墙动态封禁与端口管控";
            if (tag == L"mod12")       return L"12 · 进程-网络连接关联审计";
            if (tag == L"reports")     return L"审计报表浏览器";
            if (tag == L"ssh_config")  return L"设置 · SSH 互信与全局连接配置";
            return L"功能视图";
        }
    }

    void MainWindow::InitializeComponent()
    {
        MainWindowT::InitializeComponent();

        ExtendsContentIntoTitleBar(true);
        SetTitleBar(TitleBarDragArea());

        if (auto appWin = this->AppWindow())
        {
            appWin.Title(L"通信安全运维控制台 — Windows 远程系统与网络安全管理工具包");
            appWin.Resize({ 1320, 860 });
        }

        m_config.AutoLocateRoot();

        m_isDark = (Application::Current().RequestedTheme() == ApplicationTheme::Dark);
        ApplyTheme(m_isDark);
        SetConsoleExpanded(false);

        InitContext();
        RefreshHeaderStatus();

        this->Closed([this](IInspectable const&, WindowEventArgs const&)
        {
            m_runner.Cancel();
        });

        NavigateToTag(L"dashboard");
    }

    void MainWindow::InitContext()
    {
        m_ctx = std::make_shared<app_views::AppContext>();
        m_ctx->config = &m_config;
        m_ctx->runner = &m_runner;
        m_ctx->dispatcher = this->DispatcherQueue();

        m_ctx->xamlRoot = [this]() -> XamlRoot
        {
            return RootHost().XamlRoot();
        };

        m_ctx->currentTheme = [this]() -> ElementTheme
        {
            return m_isDark ? ElementTheme::Dark : ElementTheme::Light;
        };

        m_ctx->navigateTo = [this](std::wstring const& tag)
        {
            NavigateToTag(tag);
        };

        m_ctx->refreshHeaderStatus = [this]()
        {
            RefreshHeaderStatus();
        };

        m_ctx->appendConsole = [this](std::wstring const& text)
        {
            AppendConsoleText(text);
        };

        m_ctx->setConsoleStatus = [this](std::wstring const& status, bool busy, int exitCode)
        {
            SetConsoleStatus(status, busy, exitCode);
        };

        m_ctx->clearConsole = [this]()
        {
            m_consoleBuffer.clear();
            ConsoleOutputBox().Text(L"");
        };

        m_ctx->runModule = [this](
            std::wstring const& moduleFileName,
            std::wstring const& displayTitle,
            std::vector<std::wstring> const& stdinLines,
            bool syncReports,
            std::function<void(int exitCode, std::wstring const& fullOutput)> onDone)
        {
            if (m_runner.IsRunning())
            {
                AppendConsoleText(L"[提示] 当前已有任务正在执行中，请等待完成或点击「终止任务」。\r\n");
                if (onDone)
                {
                    onDone(1, L"");
                }
                return;
            }

            SetConsoleExpanded(true);
            SetConsoleStatus(L"正在执行：" + displayTitle, true, 0);

            auto dq = m_ctx->dispatcher;
            app_core::RunCallbacks cb;
            cb.onOutput = [this, dq](std::wstring const& chunk)
            {
                dq.TryEnqueue([this, chunk]()
                {
                    AppendConsoleText(chunk);
                });
            };
            cb.onFinished = [this, dq, displayTitle, onDone = std::move(onDone)](int code, std::wstring const& fullOut)
            {
                dq.TryEnqueue([this, displayTitle, code, fullOut, onDone]()
                {
                    std::wstring st = (code == 0)
                        ? (L"已完成：" + displayTitle + L" (退出码 0)")
                        : (L"已结束：" + displayTitle + L" (退出码 " + std::to_wstring(code) + L")");
                    SetConsoleStatus(st, false, code);
                    if (onDone)
                    {
                        onDone(code, fullOut);
                    }
                });
            };

            if (!m_runner.RunModuleAsync(m_config, moduleFileName, displayTitle, stdinLines, syncReports, std::move(cb)))
            {
                SetConsoleStatus(L"忙碌中", false, 1);
            }
        };

        m_ctx->runRawCommand = [this](
            std::wstring const& title,
            std::wstring const& commandLine,
            std::wstring const& workingDir,
            std::string const& stdinAnsi,
            std::function<void(int exitCode, std::wstring const& fullOutput)> onDone)
        {
            if (m_runner.IsRunning())
            {
                AppendConsoleText(L"[提示] 当前已有任务正在执行中，请等待完成或点击「终止任务」。\r\n");
                if (onDone)
                {
                    onDone(1, L"");
                }
                return;
            }

            SetConsoleExpanded(true);
            SetConsoleStatus(L"正在执行：" + title, true, 0);

            auto dq = m_ctx->dispatcher;
            app_core::RunCallbacks cb;
            cb.onOutput = [this, dq](std::wstring const& chunk)
            {
                dq.TryEnqueue([this, chunk]()
                {
                    AppendConsoleText(chunk);
                });
            };
            cb.onFinished = [this, dq, title, onDone = std::move(onDone)](int code, std::wstring const& fullOut)
            {
                dq.TryEnqueue([this, title, code, fullOut, onDone]()
                {
                    std::wstring st = (code == 0)
                        ? (L"已完成：" + title + L" (退出码 0)")
                        : (L"已结束：" + title + L" (退出码 " + std::to_wstring(code) + L")");
                    SetConsoleStatus(st, false, code);
                    if (onDone)
                    {
                        onDone(code, fullOut);
                    }
                });
            };

            if (!m_runner.RunRawCommandAsync(title, commandLine, workingDir, stdinAnsi, std::move(cb)))
            {
                SetConsoleStatus(L"忙碌中", false, 1);
            }
        };

        m_ctx->launchExternalModule = [this](std::wstring const& moduleFileName, bool asAdmin)
        {
            auto s = m_config.Settings();
            if (s.rootDir.empty())
            {
                AppendConsoleText(L"[错误] 未定位到脚本根目录，无法启动外部终端。\r\n");
                return;
            }
            std::filesystem::path script = m_config.ModulePath(moduleFileName);
            app_core::BatchRunner::LaunchExternalConsole(
                L"/k call \"" + script.wstring() + L"\"",
                s.rootDir.wstring(),
                asAdmin);
        };

        m_ctx->showConfirmDialog = [this](
            std::wstring title,
            std::wstring message,
            std::wstring confirmText,
            bool isDanger) -> winrt::Windows::Foundation::IAsyncOperation<bool>
        {
            co_return co_await app_views::factory::ShowConfirmDialogAsync(
                RootHost().XamlRoot(),
                m_isDark ? ElementTheme::Dark : ElementTheme::Light,
                std::move(title),
                std::move(message),
                std::move(confirmText),
                isDanger);
        };
    }

    void MainWindow::RefreshHeaderStatus()
    {
        auto s = m_config.Settings();
        if (s.remoteMode)
        {
            ModeBadgeText().Text(L"远程 SSH · " + s.remoteUser + L"@" + s.remoteHost + L":" + s.remotePort);
        }
        else
        {
            ModeBadgeText().Text(L"本机直接执行模式");
        }

        bool elevated = m_config.IsProcessElevated();
        if (elevated)
        {
            AdminBadgeText().Text(L"管理员权限");
            AdminDot().Fill(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 16, 137, 62)));
            AdminShieldIcon().Visibility(Visibility::Collapsed);
            AdminElevateButton().IsHitTestVisible(false);
            ToolTipService::SetToolTip(AdminElevateButton(), box_value(L"当前已以管理员身份运行"));
        }
        else
        {
            AdminBadgeText().Text(L"标准权限 · 点击提权");
            AdminDot().Fill(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 232, 152, 26)));
            AdminShieldIcon().Visibility(Visibility::Visible);
            AdminElevateButton().IsHitTestVisible(true);
            ToolTipService::SetToolTip(AdminElevateButton(), box_value(L"当前为标准用户权限，点击通过 UAC 提升至管理员身份重启"));
        }
    }

    void MainWindow::ApplyTheme(bool dark)
    {
        m_isDark = dark;
        RootHost().RequestedTheme(dark ? ElementTheme::Dark : ElementTheme::Light);
        ThemeIcon().Glyph(dark ? L"\uE706" : L"\uE708");

        if (winrt::Microsoft::UI::Windowing::AppWindowTitleBar::IsCustomizationSupported())
        {
            if (auto appWin = this->AppWindow())
            {
                auto tb = appWin.TitleBar();
                tb.ButtonBackgroundColor(winrt::Microsoft::UI::Colors::Transparent());
                tb.ButtonInactiveBackgroundColor(winrt::Microsoft::UI::Colors::Transparent());
                if (dark)
                {
                    tb.ButtonForegroundColor(winrt::Microsoft::UI::Colors::White());
                    tb.ButtonHoverForegroundColor(winrt::Microsoft::UI::Colors::White());
                    tb.ButtonHoverBackgroundColor(winrt::Microsoft::UI::ColorHelper::FromArgb(30, 255, 255, 255));
                }
                else
                {
                    tb.ButtonForegroundColor(winrt::Microsoft::UI::Colors::Black());
                    tb.ButtonHoverForegroundColor(winrt::Microsoft::UI::Colors::Black());
                    tb.ButtonHoverBackgroundColor(winrt::Microsoft::UI::ColorHelper::FromArgb(20, 0, 0, 0));
                }
            }
        }
    }

    void MainWindow::NavigateToTag(std::wstring const& tag)
    {
        m_currentTag = tag;

        bool const isHome = (tag == L"dashboard" || tag.empty());
        BackButton().Visibility(isHome ? Visibility::Collapsed : Visibility::Visible);
        SubPageHeaderBar().Visibility(isHome ? Visibility::Collapsed : Visibility::Visible);
        if (!isHome)
        {
            SubPageTitleText().Text(SubPageDisplayName(tag));
        }

        if (tag == L"ssh_config")
        {
            if (auto accentStyle = app_views::factory::TryGetAppStyle(L"AccentButtonStyle"))
            {
                SettingsButton().Style(accentStyle);
            }
        }
        else
        {
            SettingsButton().ClearValue(FrameworkElement::StyleProperty());
        }

        UIElement view{ nullptr };
        if (tag == L"dashboard")        view = app_views::BuildDashboardView(m_ctx);
        else if (tag == L"mod01")       view = app_views::BuildModule01View(m_ctx);
        else if (tag == L"mod02")       view = app_views::BuildModule02View(m_ctx);
        else if (tag == L"mod03")       view = app_views::BuildModule03View(m_ctx);
        else if (tag == L"mod04")       view = app_views::BuildModule04View(m_ctx);
        else if (tag == L"mod05")       view = app_views::BuildModule05View(m_ctx);
        else if (tag == L"mod06")       view = app_views::BuildModule06View(m_ctx);
        else if (tag == L"mod07")       view = app_views::BuildModule07View(m_ctx);
        else if (tag == L"mod08")       view = app_views::BuildModule08View(m_ctx);
        else if (tag == L"mod09")       view = app_views::BuildModule09View(m_ctx);
        else if (tag == L"mod10")       view = app_views::BuildModule10View(m_ctx);
        else if (tag == L"mod11")       view = app_views::BuildModule11View(m_ctx);
        else if (tag == L"mod12")       view = app_views::BuildModule12View(m_ctx);
        else if (tag == L"reports")     view = app_views::BuildReportsView(m_ctx);
        else if (tag == L"ssh_config")  view = app_views::BuildSshConfigView(m_ctx);
        else                            view = app_views::BuildDashboardView(m_ctx);

        PageHost().Children().Clear();
        if (view != nullptr)
        {
            PageHost().Children().Append(view);
        }
        PageScrollViewer().ChangeView(nullptr, 0.0, nullptr, true);
    }

    void MainWindow::OnBackClick(IInspectable const&, RoutedEventArgs const&)
    {
        NavigateToTag(L"dashboard");
    }

    void MainWindow::OnSettingsClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_currentTag == L"ssh_config")
        {
            NavigateToTag(L"dashboard");
        }
        else
        {
            NavigateToTag(L"ssh_config");
        }
    }

    void MainWindow::OnElevateAdminClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_config.IsProcessElevated())
        {
            RefreshHeaderStatus();
            return;
        }

        if (m_runner.IsRunning())
        {
            SetConsoleExpanded(true);
            AppendConsoleText(L"[提示] 当前有任务正在执行中，请等待完成或点击「终止任务」后再提权重启。\r\n");
            return;
        }

        DWORD err = 0;
        bool exitedEarly = false;
        DWORD childExitCode = 0;
        if (app_core::BatchRunner::RelaunchAsAdministrator(err, exitedEarly, childExitCode))
        {
            m_runner.Cancel();
            this->Close();
            return;
        }

        SetConsoleExpanded(true);
        if (err == ERROR_CANCELLED)
        {
            AppendConsoleText(L"[提示] 已取消 UAC 管理员提权请求。\r\n");
        }
        else if (exitedEarly)
        {
            std::wostringstream oss;
            oss << L"0x" << std::uppercase << std::hex << std::setw(8) << std::setfill(L'0') << childExitCode;
            AppendConsoleText(L"[警告] 提权启动的新实例在初始化阶段异常退出（退出码 " + oss.str() +
                              L"），已保留当前窗口。\r\n");
        }
        else
        {
            AppendConsoleText(L"[警告] 提权重启失败 (Win32 错误码 " + std::to_wstring(err) +
                              L")。你也可以右键 ui.exe 选择「以管理员身份运行」。\r\n");
        }
    }

    void MainWindow::OnThemeToggleClick(IInspectable const&, RoutedEventArgs const&)
    {
        ApplyTheme(!m_isDark);
        // Re-render current page so ThemeResource styles evaluate cleanly under the new theme
        NavigateToTag(m_currentTag);
    }

    void MainWindow::AppendConsoleText(std::wstring const& chunk)
    {
        m_consoleBuffer.append(chunk);
        constexpr size_t kMaxConsoleChars = 65536;
        if (m_consoleBuffer.size() > kMaxConsoleChars)
        {
            m_consoleBuffer.erase(0, m_consoleBuffer.size() - kMaxConsoleChars);
        }
        ConsoleOutputBox().Text(m_consoleBuffer);
        ScrollConsoleToBottom();
    }

    void MainWindow::ScrollConsoleToBottom()
    {
        if (auto sv = FindScrollViewerDescendant(ConsoleOutputBox()))
        {
            sv.ChangeView(nullptr, sv.ScrollableHeight(), nullptr, true);
        }
    }

    void MainWindow::SetConsoleStatus(std::wstring const& status, bool busy, int /*exitCode*/)
    {
        ConsoleStatusText().Text(status);
        ConsoleBusyRing().IsActive(busy);
        ConsoleBusyRing().Visibility(busy ? Visibility::Visible : Visibility::Collapsed);
        StopTaskButton().IsEnabled(busy);
    }

    void MainWindow::SetConsoleExpanded(bool expanded)
    {
        m_consoleExpanded = expanded;
        ConsoleBodyBorder().Visibility(expanded ? Visibility::Visible : Visibility::Collapsed);
        ToggleConsoleIcon().Glyph(expanded ? L"\uE70D" : L"\uE70E");
    }

    void MainWindow::OnStopTaskClick(IInspectable const&, RoutedEventArgs const&)
    {
        m_runner.Cancel();
    }

    void MainWindow::OnCopyConsoleClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_consoleBuffer.empty())
        {
            return;
        }
        winrt::Windows::ApplicationModel::DataTransfer::DataPackage pkg;
        pkg.SetText(m_consoleBuffer);
        winrt::Windows::ApplicationModel::DataTransfer::Clipboard::SetContent(pkg);
    }

    void MainWindow::OnClearConsoleClick(IInspectable const&, RoutedEventArgs const&)
    {
        m_consoleBuffer.clear();
        ConsoleOutputBox().Text(L"");
        if (!m_runner.IsRunning())
        {
            SetConsoleStatus(L"就绪", false, 0);
        }
    }

    void MainWindow::OnOpenClassicCmdClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto s = m_config.Settings();
        if (!s.rootDir.empty())
        {
            app_core::BatchRunner::LaunchExternalConsole(
                L"/k call \"" + m_config.MainBatPath().wstring() + L"\"",
                s.rootDir.wstring(),
                false);
        }
    }

    void MainWindow::OnToggleConsoleClick(IInspectable const&, RoutedEventArgs const&)
    {
        SetConsoleExpanded(!m_consoleExpanded);
    }
}
