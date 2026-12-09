#include "pch.h"
#include "Views/DashboardView.h"
#include "Views/UiFactory.h"

namespace ui::views
{
    using namespace winrt;
    using namespace winrt::Windows::Foundation;
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    using namespace winrt::Microsoft::UI::Xaml::Media;
    using namespace ui::views::factory;

    namespace
    {
        struct QuickModuleInfo
        {
            wchar_t const* tag;
            wchar_t const* number;
            wchar_t const* glyph;
            wchar_t const* title;
            wchar_t const* summary;
        };

        constexpr QuickModuleInfo kQuickModules[] = {
            { L"mod01", L"01", L"\uE9D9", L"进程终止管理", L"taskkill /f 精准结束异常或恶意进程" },
            { L"mod02", L"02", L"\uE74D", L"系统垃圾清理", L"清理 Temp 临时目录与运行残留日志" },
            { L"mod03", L"03", L"\uE774", L"网站屏蔽重定向", L"修改 hosts 域名映射并自动刷新 DNS" },
            { L"mod04", L"04", L"\uE7E8", L"远程电源调度", L"shutdown /s /r 定时关机重启与 /a 撤回" },
            { L"mod05", L"05", L"\uE716", L"本地账户管理", L"net user 账户列表、创建、改密、启停删" },
            { L"mod06", L"06", L"\uE839", L"ARP 静态绑定", L"IP-MAC 绑定与一键固化网关防 ARP 欺骗" },
            { L"mod07", L"07", L"\uE9D2", L"网络连接审计", L"netstat -ano 监听/外联筛选导出 TXT/CSV" },
            { L"mod08", L"08", L"\uE823", L"定时计划任务", L"schtasks 自动化巡检与定时任务调度" },
            { L"mod09", L"09", L"\uE72C", L"DNS 缓存管理", L"flushdns / displaydns / registerdns" },
            { L"mod10", L"10", L"\uE8FD", L"进程状态报表", L"tasklist /fo table & csv 结构化快照导出" },
            { L"mod11", L"11", L"\uEA18", L"防火墙动态封禁", L"netsh advfirewall 封禁可疑 IP 与高危端口" },
            { L"mod12", L"12", L"\uE9F9", L"进程网络关联审计", L"PID 联立 netstat 与 tasklist 定位外联进程" }
        };
    }

    UIElement BuildDashboardView(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto const snap = ctx->config->Settings();
        auto const reports = ctx->config->ScanReports();

        std::wstring modeBadgeText = snap.remoteMode
            ? (L"远程 SSH · " + snap.remoteUser + L"@" + snap.remoteHost + L":" + snap.remotePort)
            : L"本机直接执行模式";

        root.Children().Append(MakePageHeader(
            L"\uE80F",
            L"通信安全运维概览",
            L"Windows 远程系统与网络安全管理工具包 · Fluent 2 图形控制台",
            modeBadgeText,
            !ctx->config->HasValidRoot()));

        if (!ctx->config->HasValidRoot())
        {
            InfoBar warnBar = MakeInfoBar(
                L"未自动定位到脚本根目录",
                L"未能找到包含 config.bat 与 modules\\ 的脚本目录，请前往「SSH 互信与连接配置」手动指定路径。",
                InfoBarSeverity::Warning);
            Button goCfg = MakeStandardButton(L"\uE713", L"前往配置");
            goCfg.Click([ctx](IInspectable const&, RoutedEventArgs const&) { ctx->navigateTo(L"ssh_config"); });
            warnBar.ActionButton(goCfg);
            root.Children().Append(warnBar);
        }

        // 1. Top Control Banner Card
        StackPanel bannerBody;
        bannerBody.Spacing(14);

        Grid bannerTop;
        ColumnDefinition bCol0;
        bCol0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        ColumnDefinition bCol1;
        bCol1.Width(GridLengthHelper::Auto());
        bannerTop.ColumnDefinitions().Append(bCol0);
        bannerTop.ColumnDefinitions().Append(bCol1);

        StackPanel statusInfo;
        statusInfo.Spacing(4);
        statusInfo.Children().Append(MakeSectionTitle(L"主控运行模式与目标节点"));

        TextBlock targetDetail = MakeCaption(L"");
        targetDetail.FontSize(13);
        auto updateTargetText = [ctx, targetDetail]()
        {
            auto s = ctx->config->Settings();
            if (s.remoteMode)
            {
                targetDetail.Text(L"当前调度架构：SSH Agentless  |  目标主机：" + s.remoteUser + L"@" + s.remoteHost + L":" + s.remotePort +
                                  L"  |  临时落地目录：" + s.remoteTempDir);
            }
            else
            {
                targetDetail.Text(L"当前调度架构：本机直接调用 (Local-First)  |  脚本根目录：" + s.rootDir.wstring());
            }
        };
        updateTargetText();
        statusInfo.Children().Append(targetDetail);
        Grid::SetColumn(statusInfo, 0);
        bannerTop.Children().Append(statusInfo);

        ToggleSwitch modeSwitch;
        modeSwitch.Header(box_value(L"执行模式切换"));
        modeSwitch.OnContent(box_value(L"远程 SSH 模式"));
        modeSwitch.OffContent(box_value(L"本机直接模式"));
        modeSwitch.IsOn(snap.remoteMode);
        modeSwitch.VerticalAlignment(VerticalAlignment::Center);
        modeSwitch.Toggled([ctx, modeSwitch, updateTargetText](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->config->SetRemoteMode(modeSwitch.IsOn());
            updateTargetText();
            ctx->refreshHeaderStatus();
        });
        Grid::SetColumn(modeSwitch, 1);
        bannerTop.Children().Append(modeSwitch);
        bannerBody.Children().Append(bannerTop);

        // Quick Action Buttons + inline probe status
        StackPanel probeHost;
        probeHost.Spacing(8);
        probeHost.Visibility(Visibility::Collapsed);

        StackPanel actionRow;
        actionRow.Orientation(Orientation::Horizontal);
        actionRow.Spacing(10);

        Button probeBtn = MakeAccentButton(L"\uE701", L"探测 SSH 互信连通性");
        Button cfgBtn = MakeStandardButton(L"\uE713", L"前往连接配置");
        Button cmdBtn = MakeStandardButton(L"\uE756", L"启动经典 main.bat 控制台");

        winrt::weak_ref<StackPanel> weakRoot(root);
        probeBtn.Click([ctx, probeBtn, probeHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            auto s = ctx->config->Settings();
            std::wstring keyOpt;
            std::error_code ec;
            if (!s.sshKeyPath.empty() && std::filesystem::exists(s.sshKeyPath, ec))
            {
                keyOpt = L"-i \"" + s.sshKeyPath + L"\" ";
            }
            std::wstring cmd =
                L"ssh " + keyOpt +
                L"-p " + s.remotePort +
                L" -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new " +
                s.remoteUser + L"@" + s.remoteHost + L" \"echo [SSH_AUTH_SUCCESS]\"";

            probeBtn.IsEnabled(false);
            probeHost.Children().Clear();
            probeHost.Children().Append(MakeInfoBar(L"正在探测", L"正在向 " + s.remoteUser + L"@" + s.remoteHost + L":" + s.remotePort + L" 发起非对称密钥免密握手...", InfoBarSeverity::Informational));
            probeHost.Visibility(Visibility::Visible);

            ctx->runRawCommand(L"SSH 互信免密连通性探测", cmd, s.rootDir.wstring(), "",
                [weakRoot, probeBtn, probeHost, s](int exitCode, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    probeBtn.IsEnabled(true);
                    probeHost.Children().Clear();
                    if (exitCode == 0)
                    {
                        probeHost.Children().Append(MakeInfoBar(
                            L"SSH 免密互信通过",
                            L"目标主机 " + s.remoteUser + L"@" + s.remoteHost + L":" + s.remotePort + L" 握手成功，可执行远程运维。",
                            InfoBarSeverity::Success));
                    }
                    else
                    {
                        probeHost.Children().Append(MakeInfoBar(
                            L"SSH 免密连接失败 (退出码 " + std::to_wstring(exitCode) + L")",
                            L"请检查目标机 OpenSSH Server 服务、网络可达性/端口映射，或前往「SSH 互信与连接配置」部署公钥。",
                            InfoBarSeverity::Error));
                    }
                });
        });

        cfgBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&) { ctx->navigateTo(L"ssh_config"); });
        cmdBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            auto s = ctx->config->Settings();
            if (!s.rootDir.empty())
            {
                core::BatchRunner::LaunchExternalConsole(
                    L"/k call \"" + ctx->config->MainBatPath().wstring() + L"\"",
                    s.rootDir.wstring(),
                    false);
            }
        });

        actionRow.Children().Append(probeBtn);
        actionRow.Children().Append(cfgBtn);
        actionRow.Children().Append(cmdBtn);
        bannerBody.Children().Append(actionRow);
        bannerBody.Children().Append(probeHost);

        root.Children().Append(MakeCard(bannerBody));

        // 2. 12 Module Launch Grid (4x3 Unified, Uncategorized) + Reports Hub Button
        StackPanel modSection;
        modSection.Spacing(14);

        Grid modHeaderRow;
        ColumnDefinition mh0, mh1;
        mh0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        mh1.Width(GridLengthHelper::Auto());
        modHeaderRow.ColumnDefinitions().Append(mh0);
        modHeaderRow.ColumnDefinitions().Append(mh1);

        StackPanel mhLeft;
        mhLeft.Spacing(2);
        mhLeft.Children().Append(MakeSectionTitle(L"安全运维功能模块入口"));
        mhLeft.Children().Append(MakeCaption(L"点击下方任意功能模块卡片即可进入对应运维页面；完整报表请在右侧进入「审计报表浏览器」。"));
        Grid::SetColumn(mhLeft, 0);
        modHeaderRow.Children().Append(mhLeft);

        Button openReportsBtn = MakeAccentButton(L"\uE8A5", L"打开审计报表浏览器 (" + std::to_wstring(reports.size()) + L")");
        openReportsBtn.VerticalAlignment(VerticalAlignment::Center);
        openReportsBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&) { ctx->navigateTo(L"reports"); });
        Grid::SetColumn(openReportsBtn, 1);
        modHeaderRow.Children().Append(openReportsBtn);
        modSection.Children().Append(modHeaderRow);

        Grid modGrid;
        modGrid.ColumnSpacing(10);
        modGrid.RowSpacing(10);
        for (int c = 0; c < 4; ++c)
        {
            ColumnDefinition col;
            col.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
            modGrid.ColumnDefinitions().Append(col);
        }
        for (int r = 0; r < 3; ++r)
        {
            RowDefinition row;
            row.Height(GridLengthHelper::Auto());
            modGrid.RowDefinitions().Append(row);
        }

        for (int idx = 0; idx < 12; ++idx)
        {
            auto const& m = kQuickModules[idx];
            Button tile;
            tile.HorizontalAlignment(HorizontalAlignment::Stretch);
            tile.VerticalAlignment(VerticalAlignment::Stretch);
            tile.HorizontalContentAlignment(HorizontalAlignment::Left);
            tile.VerticalContentAlignment(VerticalAlignment::Top);
            tile.Padding(ThicknessHelper::FromUniformLength(14));
            tile.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));

            StackPanel content;
            content.Spacing(6);

            StackPanel head;
            head.Orientation(Orientation::Horizontal);
            head.Spacing(8);
            FontIcon ic = MakeIcon(m.glyph, 16, true);
            head.Children().Append(ic);

            TextBlock numTb;
            if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
            {
                numTb.Style(style);
            }
            numTb.Text(std::wstring(m.number) + L" · " + m.title);
            numTb.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
            numTb.FontSize(14);
            head.Children().Append(numTb);
            content.Children().Append(head);

            TextBlock sumTb = MakeCaption(m.summary);
            sumTb.MaxLines(2);
            content.Children().Append(sumTb);

            tile.Content(content);
            std::wstring targetTag = m.tag;
            tile.Click([ctx, targetTag](IInspectable const&, RoutedEventArgs const&)
            {
                ctx->navigateTo(targetTag);
            });

            Grid::SetRow(tile, idx / 4);
            Grid::SetColumn(tile, idx % 4);
            modGrid.Children().Append(tile);
        }
        modSection.Children().Append(modGrid);

        root.Children().Append(MakeCard(modSection, 16.0));

        // 5. Recent Audit Records
        StackPanel auditStack;
        auditStack.Spacing(10);
        auditStack.Children().Append(MakeSectionTitle(L"本次会话操作审计记录"));

        auto history = ctx->config->AuditHistory();
        if (history.empty())
        {
            auditStack.Children().Append(MakeCaption(L"暂无执行记录。运行任意模块后，审计摘要将实时记录于此并落盘至 output\\logs\\。"));
        }
        else
        {
            size_t const showCount = std::min<size_t>(history.size(), 8);
            for (size_t i = 0; i < showCount; ++i)
            {
                auto const& rec = history[i];
                Grid row;
                ColumnDefinition c0, c1, c2;
                c0.Width(GridLengthHelper::FromValueAndType(155, GridUnitType::Pixel));
                c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
                c2.Width(GridLengthHelper::Auto());
                row.ColumnDefinitions().Append(c0);
                row.ColumnDefinitions().Append(c1);
                row.ColumnDefinitions().Append(c2);

                TextBlock ts = MakeCaption(rec.timestamp);
                ts.VerticalAlignment(VerticalAlignment::Center);
                Grid::SetColumn(ts, 0);
                row.Children().Append(ts);

                TextBlock desc;
                if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
                {
                    desc.Style(style);
                }
                desc.Text(L"[" + rec.modeText + L" · " + rec.target + L"]  " + rec.moduleTitle);
                desc.VerticalAlignment(VerticalAlignment::Center);
                desc.TextWrapping(TextWrapping::Wrap);
                Grid::SetColumn(desc, 1);
                row.Children().Append(desc);

                Border pill;
                pill.CornerRadius(CornerRadiusHelper::FromUniformRadius(10));
                pill.Padding(ThicknessHelper::FromLengths(8, 3, 8, 3));
                pill.VerticalAlignment(VerticalAlignment::Center);
                bool ok = (rec.exitCode == 0);
                pill.Background(SolidColorBrush(ok
                    ? winrt::Microsoft::UI::ColorHelper::FromArgb(32, 16, 137, 62)
                    : winrt::Microsoft::UI::ColorHelper::FromArgb(36, 196, 43, 28)));
                TextBlock codeTb;
                if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
                {
                    codeTb.Style(style);
                }
                codeTb.FontSize(11);
                codeTb.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
                codeTb.Text(ok ? L"成功 (0)" : (L"退出码 " + std::to_wstring(rec.exitCode)));
                pill.Child(codeTb);
                Grid::SetColumn(pill, 2);
                row.Children().Append(pill);

                auditStack.Children().Append(MakeSubCard(row, 10.0));
            }
        }
        root.Children().Append(MakeCard(auditStack, 16.0));

        return root;
    }
}
