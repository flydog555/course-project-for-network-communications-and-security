#include "pch.h"
#include "Views/SystemModulesView.h"
#include "Views/UiFactory.h"
#include "Core/EncodingUtils.h"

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
        std::wstring ModeBadgeForModule(std::shared_ptr<AppContext> const& ctx)
        {
            auto s = ctx->config->Settings();
            return s.remoteMode ? (L"远程 SSH · " + s.remoteHost) : L"本机执行模式";
        }

        void SetFeedback(StackPanel const& host, std::wstring const& title, std::wstring const& msg, InfoBarSeverity sev)
        {
            host.Children().Clear();
            host.Children().Append(MakeInfoBar(title, msg, sev));
            host.Visibility(Visibility::Visible);
        }

        InfoBar BuildNonAdminBanner(std::shared_ptr<AppContext> const& ctx, wchar_t const* moduleFile)
        {
            InfoBar bar = MakeInfoBar(
                L"当前客户端未以管理员身份运行",
                L"本地直接修改系统目录、hosts、用户账户或 ARP 绑定需要管理员特权，否则可能返回拒绝访问。您可以提权打开外部终端运行该模块。",
                InfoBarSeverity::Warning);
            Button btn = MakeStandardButton(L"\uEA18", L"以管理员终端运行");
            std::wstring file(moduleFile);
            btn.Click([ctx, file](IInspectable const&, RoutedEventArgs const&)
            {
                ctx->launchExternalModule(file, true);
            });
            bar.ActionButton(btn);
            return bar;
        }

        Button MakeExternalTerminalBtn(std::shared_ptr<AppContext> const& ctx, wchar_t const* moduleFile, bool askAdmin = false)
        {
            Button btn = MakeStandardButton(L"\uE756", L"在外部终端交互运行");
            std::wstring file(moduleFile);
            btn.Click([ctx, file, askAdmin](IInspectable const&, RoutedEventArgs const&)
            {
                ctx->launchExternalModule(file, askAdmin);
            });
            return btn;
        }

        struct ProcItem
        {
            std::wstring name;
            std::wstring pid;
            std::wstring mem;
        };
    }

    // =========================================================================
    // Module 01: 1_kill_process.bat
    // =========================================================================
    UIElement BuildModule01View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        root.Children().Append(MakePageHeader(
            L"\uE9D9",
            L"模块 01 · 进程终止管理",
            L"对应脚本：modules\\1_kill_process.bat (taskkill /f)",
            ModeBadgeForModule(ctx)));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        // Action Card
        StackPanel formBody;
        formBody.Spacing(14);
        formBody.Children().Append(MakeSectionTitle(L"强制终止指定进程"));
        formBody.Children().Append(MakeCaption(L"输入目标进程映像名（如 notepad.exe）或纯数字 PID（如 1234），或从下方运行进程列表中单击选择自动填充。"));

        TextBox targetBox{ nullptr };
        formBody.Children().Append(MakeLabeledInput(L"目标进程名或 PID", L"例如 notepad.exe 或 1234", L"", targetBox));

        StackPanel btnRow;
        btnRow.Orientation(Orientation::Horizontal);
        btnRow.Spacing(10);
        Button killBtn = MakeDangerButton(L"\uE711", L"强制终止进程");
        Button extBtn = MakeExternalTerminalBtn(ctx, L"1_kill_process.bat");
        btnRow.Children().Append(killBtn);
        btnRow.Children().Append(extBtn);
        formBody.Children().Append(btnRow);

        winrt::weak_ref<StackPanel> weakRoot(root);
        killBtn.Click([ctx, targetBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            std::wstring target = core::Trim(targetBox.Text().c_str());
            if (target.empty())
            {
                SetFeedback(feedbackHost, L"参数不能为空", L"请先输入进程名称或 PID。", InfoBarSeverity::Error);
                co_return;
            }
            bool ok = co_await ctx->showConfirmDialog(
                L"确认强制终止进程",
                L"确定要强制结束进程 [" + target + L"] 吗？未保存的数据将会丢失。",
                L"确认终止",
                true);
            if (!ok)
            {
                co_return;
            }
            if (auto alive = weakRoot.get(); !alive)
            {
                co_return;
            }
            SetFeedback(feedbackHost, L"正在执行", L"正在调度终止进程 [" + target + L"] ...", InfoBarSeverity::Informational);
            ctx->runModule(L"1_kill_process.bat", L"01 终止进程: " + target, { target }, false,
                [weakRoot, feedbackHost, target](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"执行成功", L"进程 [" + target + L"] 已成功终止。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"终止未完成 (退出码 " + std::to_wstring(code) + L")", L"请查看下方终端日志确认进程是否存在或权限是否足够。", InfoBarSeverity::Error);
                    }
                });
        });

        root.Children().Append(MakeCard(formBody));

        // Process Quick-Picker Card
        StackPanel pickerBody;
        pickerBody.Spacing(12);

        Grid pickerHeader;
        ColumnDefinition pc0, pc1;
        pc0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        pc1.Width(GridLengthHelper::Auto());
        pickerHeader.ColumnDefinitions().Append(pc0);
        pickerHeader.ColumnDefinitions().Append(pc1);

        StackPanel pTitleStack;
        pTitleStack.Spacing(2);
        pTitleStack.Children().Append(MakeSectionTitle(L"实时进程快选列表 (tasklist /fo csv /nh)"));
        pTitleStack.Children().Append(MakeCaption(L"点击任意进程行即可自动填充其 PID 到上方输入框。"));
        Grid::SetColumn(pTitleStack, 0);
        pickerHeader.Children().Append(pTitleStack);

        Button refreshBtn = MakeAccentButton(L"\uE72C", L"刷新运行中进程");
        Grid::SetColumn(refreshBtn, 1);
        pickerHeader.Children().Append(refreshBtn);
        pickerBody.Children().Append(pickerHeader);

        TextBox filterBox;
        filterBox.PlaceholderText(L"输入进程名或 PID 关键词实时过滤（如 chrome、svchost、cmd）...");
        pickerBody.Children().Append(filterBox);

        ListView procList;
        procList.MaxHeight(280);
        procList.SelectionMode(ListViewSelectionMode::Single);

        TextBlock countLabel = MakeCaption(L"尚未加载进程列表，点击「刷新运行中进程」获取。");
        pickerBody.Children().Append(countLabel);
        pickerBody.Children().Append(procList);

        auto cachedProcs = std::make_shared<std::vector<ProcItem>>();
        auto renderList = [cachedProcs, procList, filterBox, countLabel]()
        {
            procList.Items().Clear();
            std::wstring kw = core::ToLower(core::Trim(filterBox.Text().c_str()));
            size_t shown = 0;
            for (auto const& p : *cachedProcs)
            {
                if (!kw.empty())
                {
                    if (core::ToLower(p.name).find(kw) == std::wstring::npos &&
                        core::ToLower(p.pid).find(kw) == std::wstring::npos)
                    {
                        continue;
                    }
                }
                Grid row;
                row.Tag(box_value(p.pid));
                row.Padding(ThicknessHelper::FromLengths(4, 2, 4, 2));
                ColumnDefinition c0, c1, c2;
                c0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
                c1.Width(GridLengthHelper::FromValueAndType(110, GridUnitType::Pixel));
                c2.Width(GridLengthHelper::FromValueAndType(120, GridUnitType::Pixel));
                row.ColumnDefinitions().Append(c0);
                row.ColumnDefinitions().Append(c1);
                row.ColumnDefinitions().Append(c2);

                TextBlock nTb;
                if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
                {
                    nTb.Style(style);
                }
                nTb.Text(p.name);
                nTb.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
                Grid::SetColumn(nTb, 0);
                row.Children().Append(nTb);

                TextBlock pidTb = MakeCaption(L"PID: " + p.pid);
                Grid::SetColumn(pidTb, 1);
                row.Children().Append(pidTb);

                TextBlock memTb = MakeCaption(p.mem);
                memTb.HorizontalAlignment(HorizontalAlignment::Right);
                Grid::SetColumn(memTb, 2);
                row.Children().Append(memTb);

                procList.Items().Append(row);
                ++shown;
                if (shown >= 250)
                {
                    break;
                }
            }
            countLabel.Text(L"已显示 " + std::to_wstring(shown) + L" / 共 " + std::to_wstring(cachedProcs->size()) + L" 个进程（点击行填入 PID）");
        };

        filterBox.TextChanged([renderList](IInspectable const&, TextChangedEventArgs const&) { renderList(); });

        procList.SelectionChanged([procList, targetBox](IInspectable const&, SelectionChangedEventArgs const&)
        {
            if (auto grid = procList.SelectedItem().try_as<Grid>())
            {
                if (auto pidObj = grid.Tag())
                {
                    targetBox.Text(unbox_value<hstring>(pidObj));
                }
            }
        });

        refreshBtn.Click([ctx, refreshBtn, cachedProcs, renderList, countLabel, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            auto s = ctx->config->Settings();
            std::wstring cmd;
            if (s.remoteMode)
            {
                std::wstring keyOpt;
                std::error_code ec;
                if (!s.sshKeyPath.empty() && std::filesystem::exists(s.sshKeyPath, ec))
                {
                    keyOpt = L"-i \"" + s.sshKeyPath + L"\" ";
                }
                cmd = L"ssh " + keyOpt + L"-p " + s.remotePort +
                      L" -T -o BatchMode=yes -o ConnectTimeout=8 -o StrictHostKeyChecking=accept-new " +
                      s.remoteUser + L"@" + s.remoteHost + L" \"tasklist /fo csv /nh\"";
            }
            else
            {
                cmd = L"cmd.exe /c tasklist /fo csv /nh";
            }

            refreshBtn.IsEnabled(false);
            countLabel.Text(L"正在抓取进程快照...");

            ctx->runRawCommand(L"刷新运行中进程列表", cmd, s.rootDir.wstring(), "",
                [weakRoot, refreshBtn, cachedProcs, renderList, countLabel](int code, std::wstring const& fullOut)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    refreshBtn.IsEnabled(true);
                    if (code != 0)
                    {
                        countLabel.Text(L"获取进程列表失败（退出码 " + std::to_wstring(code) + L"），请查看终端输出。");
                        return;
                    }
                    cachedProcs->clear();
                    for (auto const& line : core::SplitLines(fullOut))
                    {
                        auto cols = core::ParseCsvLine(line);
                        if (cols.size() >= 5 && !cols[0].empty() && !cols[1].empty())
                        {
                            // Skip header or separator lines if any
                            bool pidDigits = std::all_of(cols[1].begin(), cols[1].end(), ::iswdigit);
                            if (pidDigits)
                            {
                                cachedProcs->push_back(ProcItem{ cols[0], cols[1], cols[4] });
                            }
                        }
                    }
                    renderList();
                });
        });

        root.Children().Append(MakeCard(pickerBody));
        return root;
    }

    // =========================================================================
    // Module 02: 2_clean_temp.bat
    // =========================================================================
    UIElement BuildModule02View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE74D",
            L"模块 02 · 系统垃圾清理",
            L"对应脚本：modules\\2_clean_temp.bat (del / rd 清理系统缓存)",
            ModeBadgeForModule(ctx)));

        if (!s.remoteMode && !ctx->config->IsProcessElevated())
        {
            root.Children().Append(BuildNonAdminBanner(ctx, L"2_clean_temp.bat"));
        }

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        StackPanel scopeCard;
        scopeCard.Spacing(10);
        scopeCard.Children().Append(MakeSectionTitle(L"本次清理覆盖目录范围"));

        constexpr wchar_t const* kScopes[] = {
            L"• 当前用户临时目录 (%TEMP%\\*.* 及子目录)",
            L"• 系统核心临时目录 (%SystemRoot%\\Temp\\*.* 及子目录)",
            L"• 系统运行日志与扩展临时残留 (%SystemRoot%\\*.tmp / *.log)"
        };
        for (auto const* line : kScopes)
        {
            TextBlock tb;
            if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
            {
                tb.Style(style);
            }
            tb.Text(line);
            tb.TextWrapping(TextWrapping::Wrap);
            scopeCard.Children().Append(MakeSubCard(tb, 10.0));
        }

        scopeCard.Children().Append(MakeCaption(L"安全说明：正在被系统内核或运行中程序占用的临时文件将被自动跳过，不会影响服务稳定性。"));

        StackPanel btnRow;
        btnRow.Orientation(Orientation::Horizontal);
        btnRow.Spacing(10);
        btnRow.Margin(ThicknessHelper::FromLengths(0, 6, 0, 0));
        Button cleanBtn = MakeAccentButton(L"\uE74D", L"开始清理系统垃圾");
        Button extBtn = MakeExternalTerminalBtn(ctx, L"2_clean_temp.bat", !s.remoteMode);
        btnRow.Children().Append(cleanBtn);
        btnRow.Children().Append(extBtn);
        scopeCard.Children().Append(btnRow);

        winrt::weak_ref<StackPanel> weakRoot(root);
        cleanBtn.Click([ctx, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            bool ok = co_await ctx->showConfirmDialog(
                L"确认清理系统垃圾",
                L"将清理临时目录与系统缓存残留文件（占用的文件会自动跳过），是否继续？",
                L"确认清理",
                false);
            if (!ok)
            {
                co_return;
            }
            if (auto alive = weakRoot.get(); !alive)
            {
                co_return;
            }
            SetFeedback(feedbackHost, L"正在清理", L"正在执行系统垃圾与临时目录清理...", InfoBarSeverity::Informational);
            ctx->runModule(L"2_clean_temp.bat", L"02 清理系统垃圾", { L"Y" }, false,
                [weakRoot, feedbackHost](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"清理完成", L"系统垃圾与临时缓存已清理完毕。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"清理结束 (退出码 " + std::to_wstring(code) + L")", L"部分系统目录可能因权限或占用未能清理，详见终端输出。", InfoBarSeverity::Warning);
                    }
                });
        });

        root.Children().Append(MakeCard(scopeCard));
        return root;
    }

    // =========================================================================
    // Module 03: 3_hosts_redirect.bat
    // =========================================================================
    UIElement BuildModule03View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE774",
            L"模块 03 · 网站屏蔽与重定向",
            L"对应脚本：modules\\3_hosts_redirect.bat (System32\\drivers\\etc\\hosts)",
            ModeBadgeForModule(ctx)));

        if (!s.remoteMode && !ctx->config->IsProcessElevated())
        {
            root.Children().Append(BuildNonAdminBanner(ctx, L"3_hosts_redirect.bat"));
        }

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        // Card 1: Add / Update rule
        StackPanel addCard;
        addCard.Spacing(12);
        addCard.Children().Append(MakeSectionTitle(L"添加或更新网站屏蔽 / 重定向规则"));
        addCard.Children().Append(MakeCaption(L"首次写入时脚本会自动创建 hosts.bak 初始备份，写入后自动执行 ipconfig /flushdns 使规则即时生效。"));

        Grid addInputs;
        addInputs.ColumnSpacing(12);
        ColumnDefinition ac0, ac1;
        ac0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        ac1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        addInputs.ColumnDefinitions().Append(ac0);
        addInputs.ColumnDefinitions().Append(ac1);

        TextBox domainBox{ nullptr };
        TextBox redirectIpBox{ nullptr };
        auto pDomain = MakeLabeledInput(L"目标域名 (自动过滤协议头与尾部斜杠)", L"例如 www.example.com", L"", domainBox);
        auto pIp = MakeLabeledInput(L"重定向目标 IP (默认 0.0.0.0 即屏蔽)", L"例如 0.0.0.0 或 127.0.0.1", L"0.0.0.0", redirectIpBox);
        Grid::SetColumn(pDomain, 0);
        Grid::SetColumn(pIp, 1);
        addInputs.Children().Append(pDomain);
        addInputs.Children().Append(pIp);
        addCard.Children().Append(addInputs);

        StackPanel addBtnRow;
        addBtnRow.Orientation(Orientation::Horizontal);
        addBtnRow.Spacing(8);
        Button writeRuleBtn = MakeAccentButton(L"\uE74E", L"写入规则并刷新 DNS");
        Button presetZero = MakeStandardButton(nullptr, L"填入 0.0.0.0 (屏蔽)");
        Button presetLoop = MakeStandardButton(nullptr, L"填入 127.0.0.1 (回环)");
        presetZero.Click([redirectIpBox](IInspectable const&, RoutedEventArgs const&) { redirectIpBox.Text(L"0.0.0.0"); });
        presetLoop.Click([redirectIpBox](IInspectable const&, RoutedEventArgs const&) { redirectIpBox.Text(L"127.0.0.1"); });

        writeRuleBtn.Click([ctx, domainBox, redirectIpBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring domain = core::Trim(domainBox.Text().c_str());
            std::wstring ip = core::Trim(redirectIpBox.Text().c_str());
            if (ip.empty())
            {
                ip = L"0.0.0.0";
            }
            if (domain.empty())
            {
                SetFeedback(feedbackHost, L"域名不能为空", L"请输入需要屏蔽或重定向的域名。", InfoBarSeverity::Error);
                return;
            }
            SetFeedback(feedbackHost, L"正在更新 hosts", L"正在写入映射 " + ip + L" -> " + domain + L" ...", InfoBarSeverity::Informational);
            ctx->runModule(L"3_hosts_redirect.bat", L"03 添加 hosts 规则: " + domain, { L"1", domain, ip }, false,
                [weakRoot, feedbackHost, domain, ip](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"hosts 规则已生效", L"已配置 " + ip + L" -> " + domain + L" 并自动刷新 DNS 缓存。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"写入 hosts 失败 (退出码 " + std::to_wstring(code) + L")", L"修改 hosts 需要管理员权限，请提权后重试。", InfoBarSeverity::Error);
                    }
                });
        });

        addBtnRow.Children().Append(writeRuleBtn);
        addBtnRow.Children().Append(presetZero);
        addBtnRow.Children().Append(presetLoop);
        addCard.Children().Append(addBtnRow);
        root.Children().Append(MakeCard(addCard));

        // Card 2: Remove domain rule
        StackPanel rmCard;
        rmCard.Spacing(12);
        rmCard.Children().Append(MakeSectionTitle(L"移除指定域名的重定向规则"));

        TextBox rmDomainBox{ nullptr };
        rmCard.Children().Append(MakeLabeledInput(L"待移除域名", L"例如 www.example.com", L"", rmDomainBox));

        Button rmBtn = MakeStandardButton(L"\uE74D", L"移除规则并刷新 DNS");
        rmBtn.Click([ctx, rmDomainBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring domain = core::Trim(rmDomainBox.Text().c_str());
            if (domain.empty())
            {
                SetFeedback(feedbackHost, L"域名不能为空", L"请输入要移除的域名。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(L"3_hosts_redirect.bat", L"03 移除 hosts 规则: " + domain, { L"3", domain }, false,
                [weakRoot, feedbackHost, domain](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"操作完成", L"已完成域名 [" + domain + L"] 的规则清理。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"移除失败 (退出码 " + std::to_wstring(code) + L")", L"请检查管理员权限与终端输出。", InfoBarSeverity::Error);
                    }
                });
        });
        rmCard.Children().Append(rmBtn);
        root.Children().Append(MakeCard(rmCard));

        // Card 3: View rules & Restore backup
        StackPanel viewCard;
        viewCard.Spacing(12);
        viewCard.Children().Append(MakeSectionTitle(L"查看当前 hosts 规则与备份还原"));

        StackPanel rulesListPanel;
        rulesListPanel.Spacing(6);
        rulesListPanel.Children().Append(MakeCaption(L"点击「读取当前 hosts 规则」提取系统中生效的映射条目。"));

        StackPanel viewBtnRow;
        viewBtnRow.Orientation(Orientation::Horizontal);
        viewBtnRow.Spacing(10);
        Button viewBtn = MakeAccentButton(L"\uE8A5", L"读取当前 hosts 规则");
        Button restoreBtn = MakeDangerButton(L"\uE7A7", L"还原 hosts.bak 初始备份");
        Button extBtn = MakeExternalTerminalBtn(ctx, L"3_hosts_redirect.bat", !s.remoteMode);

        viewBtn.Click([ctx, rulesListPanel, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->runModule(L"3_hosts_redirect.bat", L"03 读取 hosts 规则", { L"2" }, false,
                [weakRoot, rulesListPanel, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code != 0)
                    {
                        SetFeedback(feedbackHost, L"读取失败 (退出码 " + std::to_wstring(code) + L")", L"无法读取 hosts（可能未以管理员权限运行）。", InfoBarSeverity::Error);
                        return;
                    }
                    rulesListPanel.Children().Clear();
                    int found = 0;
                    for (auto const& rawLine : core::SplitLines(out))
                    {
                        std::wstring t = core::Trim(rawLine);
                        if (t.size() > 3 && t.front() == L'[' && t.find(L"->") != std::wstring::npos)
                        {
                            TextBlock tb;
                            if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
                            {
                                tb.Style(style);
                            }
                            tb.Text(t);
                            tb.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
                            tb.FontSize(12);
                            rulesListPanel.Children().Append(MakeSubCard(tb, 8.0));
                            ++found;
                        }
                    }
                    if (found == 0)
                    {
                        rulesListPanel.Children().Append(MakeCaption(L"当前 hosts 文件中暂无生效的自定义重定向规则。"));
                    }
                    SetFeedback(feedbackHost, L"读取完成", L"共解析到 " + std::to_wstring(found) + L" 条生效的 hosts 条目。", InfoBarSeverity::Success);
                });
        });

        restoreBtn.Click([ctx, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            bool ok = co_await ctx->showConfirmDialog(
                L"确认还原 hosts 备份",
                L"此操作将使用 hosts.bak 覆盖当前的系统 hosts 文件，所有自定义屏蔽规则都将被清除！是否继续？",
                L"确认还原",
                true);
            if (!ok)
            {
                co_return;
            }
            if (auto alive = weakRoot.get(); !alive)
            {
                co_return;
            }
            ctx->runModule(L"3_hosts_redirect.bat", L"03 还原 hosts.bak 备份", { L"4" }, false,
                [weakRoot, feedbackHost](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"还原成功", L"hosts 文件已从 hosts.bak 恢复并刷新 DNS。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"还原失败 (退出码 " + std::to_wstring(code) + L")", L"可能尚未创建 hosts.bak 备份或缺少管理员权限。", InfoBarSeverity::Error);
                    }
                });
        });

        viewBtnRow.Children().Append(viewBtn);
        viewBtnRow.Children().Append(restoreBtn);
        viewBtnRow.Children().Append(extBtn);
        viewCard.Children().Append(viewBtnRow);
        viewCard.Children().Append(rulesListPanel);
        root.Children().Append(MakeCard(viewCard));

        return root;
    }

    // =========================================================================
    // Module 04: 4_shutdown.bat
    // =========================================================================
    UIElement BuildModule04View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        root.Children().Append(MakePageHeader(
            L"\uE7E8",
            L"模块 04 · 远程/本地电源调度",
            L"对应脚本：modules\\4_shutdown.bat (shutdown /s /r /a)",
            ModeBadgeForModule(ctx)));

        root.Children().Append(MakeInfoBar(
            L"高危电源控制警示",
            L"远程关机将立即中断目标主机上的所有服务与 SSH 会话；建议预留适当倒计时以便紧急使用下方的「取消挂起任务 (shutdown /a)」撤回。",
            InfoBarSeverity::Warning));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        // Power Dispatch Card
        StackPanel card;
        card.Spacing(14);
        card.Children().Append(MakeSectionTitle(L"配置电源调度计划"));

        StackPanel radioRow;
        radioRow.Orientation(Orientation::Horizontal);
        radioRow.Spacing(20);
        RadioButton rbShutdown;
        rbShutdown.Content(box_value(L"关闭计算机 (Shutdown /s)"));
        rbShutdown.IsChecked(true);
        RadioButton rbRestart;
        rbRestart.Content(box_value(L"重启计算机 (Restart /r)"));
        radioRow.Children().Append(rbShutdown);
        radioRow.Children().Append(rbRestart);
        card.Children().Append(radioRow);

        StackPanel delayRow;
        delayRow.Orientation(Orientation::Horizontal);
        delayRow.Spacing(10);

        NumberBox delayBox;
        delayBox.Header(box_value(L"倒计时延迟时间 (秒)"));
        delayBox.Minimum(0);
        delayBox.Maximum(86400);
        delayBox.Value(60);
        delayBox.SpinButtonPlacementMode(NumberBoxSpinButtonPlacementMode::Inline);
        delayBox.Width(200);
        delayRow.Children().Append(delayBox);

        auto addPreset = [&](wchar_t const* label, double sec)
        {
            Button b = MakeStandardButton(nullptr, label);
            b.VerticalAlignment(VerticalAlignment::Bottom);
            b.Click([delayBox, sec](IInspectable const&, RoutedEventArgs const&) { delayBox.Value(sec); });
            delayRow.Children().Append(b);
        };
        addPreset(L"30 秒", 30);
        addPreset(L"60 秒", 60);
        addPreset(L"300 秒", 300);
        card.Children().Append(delayRow);

        TextBox reasonBox{ nullptr };
        card.Children().Append(MakeLabeledInput(L"关机/重启广播提示理由", L"系统管理员远程维护", L"系统管理员远程维护", reasonBox));

        StackPanel btnRow;
        btnRow.Orientation(Orientation::Horizontal);
        btnRow.Spacing(10);
        Button sendBtn = MakeDangerButton(L"\uE7E8", L"发送关机 / 重启指令");
        Button abortBtn = MakeAccentButton(L"\uE711", L"紧急取消挂起计划 (shutdown /a)");
        Button extBtn = MakeExternalTerminalBtn(ctx, L"4_shutdown.bat");

        sendBtn.Click([ctx, rbShutdown, delayBox, reasonBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            bool isShut = rbShutdown.IsChecked().Value();
            int sec = std::isnan(delayBox.Value()) ? 60 : std::max(0, static_cast<int>(delayBox.Value()));
            std::wstring reason = core::Trim(reasonBox.Text().c_str());
            if (reason.empty())
            {
                reason = L"系统管理员远程维护";
            }
            std::wstring actionName = isShut ? L"关闭计算机 (/s)" : L"重启计算机 (/r)";

            bool ok = co_await ctx->showConfirmDialog(
                L"高危操作二次确认",
                L"确定要向目标主机发送 [" + actionName + L"] 指令吗？\n倒计时：" + std::to_wstring(sec) + L" 秒\n提示信息：" + reason,
                L"确认发送",
                true);
            if (!ok)
            {
                co_return;
            }
            if (auto alive = weakRoot.get(); !alive)
            {
                co_return;
            }
            ctx->runModule(
                L"4_shutdown.bat",
                L"04 " + actionName + L" (" + std::to_wstring(sec) + L"s)",
                { isShut ? L"1" : L"2", std::to_wstring(sec), reason, L"Y" },
                false,
                [weakRoot, feedbackHost, actionName, sec](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"指令已发送", actionName + L" 将在 " + std::to_wstring(sec) + L" 秒后执行。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"发送失败 (退出码 " + std::to_wstring(code) + L")", L"可能已存在挂起的关机计划或权限不足。", InfoBarSeverity::Error);
                    }
                });
        });

        abortBtn.Click([ctx, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->runModule(L"4_shutdown.bat", L"04 取消挂起的关机/重启", { L"3" }, false,
                [weakRoot, feedbackHost](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"已中止电源计划", L"成功取消正在倒计时的关机或重启任务。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"取消返回码 " + std::to_wstring(code), L"若当前本无正在倒计时的关机任务，系统会返回错误码 1116。", InfoBarSeverity::Warning);
                    }
                });
        });

        btnRow.Children().Append(sendBtn);
        btnRow.Children().Append(abortBtn);
        btnRow.Children().Append(extBtn);
        card.Children().Append(btnRow);

        root.Children().Append(MakeCard(card));
        return root;
    }

    // =========================================================================
    // Module 05: 5_user_manager.bat
    // =========================================================================
    UIElement BuildModule05View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE716",
            L"模块 05 · 本地账户安全管理",
            L"对应脚本：modules\\5_user_manager.bat (net user / net localgroup)",
            ModeBadgeForModule(ctx)));

        if (!s.remoteMode && !ctx->config->IsProcessElevated())
        {
            root.Children().Append(BuildNonAdminBanner(ctx, L"5_user_manager.bat"));
        }

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        // Segmented Sub-navigation
        StackPanel tabBar;
        tabBar.Orientation(Orientation::Horizontal);
        tabBar.Spacing(8);
        Button tabQuery = MakeAccentButton(L"\uE716", L"查看与查询");
        Button tabCreate = MakeStandardButton(L"\uE8FA", L"创建用户");
        Button tabSec = MakeStandardButton(L"\uE8D7", L"密码与启停");
        Button tabDel = MakeStandardButton(L"\uE74D", L"删除账户");
        tabBar.Children().Append(tabQuery);
        tabBar.Children().Append(tabCreate);
        tabBar.Children().Append(tabSec);
        tabBar.Children().Append(tabDel);

        StackPanel tabWrap;
        tabWrap.Spacing(10);
        Grid tabHeader;
        ColumnDefinition tc0, tc1;
        tc0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        tc1.Width(GridLengthHelper::Auto());
        tabHeader.ColumnDefinitions().Append(tc0);
        tabHeader.ColumnDefinitions().Append(tc1);
        Grid::SetColumn(tabBar, 0);
        tabHeader.Children().Append(tabBar);
        Button extBtn = MakeExternalTerminalBtn(ctx, L"5_user_manager.bat", !s.remoteMode);
        Grid::SetColumn(extBtn, 1);
        tabHeader.Children().Append(extBtn);
        tabWrap.Children().Append(tabHeader);
        root.Children().Append(MakeCard(tabWrap, 12.0));

        // 4 Sub-panels
        // Panel 1: List & Query
        StackPanel panelQuery;
        panelQuery.Spacing(12);
        panelQuery.Children().Append(MakeSectionTitle(L"本地用户列表与详细信息查询"));

        TextBox queryOutBox;
        queryOutBox.IsReadOnly(true);
        queryOutBox.AcceptsReturn(true);
        queryOutBox.TextWrapping(TextWrapping::Wrap);
        queryOutBox.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        queryOutBox.FontSize(12);
        queryOutBox.MinHeight(140);
        queryOutBox.MaxHeight(260);
        queryOutBox.PlaceholderText(L"点击上方按钮后，用户列表或账户安全属性预览将显示在这里...");

        Button listBtn = MakeAccentButton(L"\uE8FD", L"获取所有本地用户列表");
        listBtn.Click([ctx, queryOutBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->runModule(L"5_user_manager.bat", L"05 查看本地用户列表", { L"1" }, false,
                [weakRoot, queryOutBox, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    queryOutBox.Text(out);
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"查询完成", L"已成功获取系统本地用户列表。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"查询失败 (退出码 " + std::to_wstring(code) + L")", L"请检查终端输出。", InfoBarSeverity::Error);
                    }
                });
        });

        TextBox qUserBox{ nullptr };
        panelQuery.Children().Append(listBtn);
        panelQuery.Children().Append(MakeLabeledInput(L"查询指定用户详细信息", L"输入用户名，例如 Administrator", L"", qUserBox));
        Button qBtn = MakeStandardButton(L"\uE721", L"查询指定用户属性");
        qBtn.Click([ctx, qUserBox, queryOutBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring user = core::Trim(qUserBox.Text().c_str());
            if (user.empty())
            {
                SetFeedback(feedbackHost, L"用户名不能为空", L"请输入要查询的本地用户名。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(L"5_user_manager.bat", L"05 查询用户: " + user, { L"2", user }, false,
                [weakRoot, queryOutBox, feedbackHost, user](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    queryOutBox.Text(out);
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"查询成功", L"已检索用户 [" + user + L"] 的详细账户安全信息。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"查询未完成 (退出码 " + std::to_wstring(code) + L")", L"请确认用户名是否存在。", InfoBarSeverity::Error);
                    }
                });
        });
        panelQuery.Children().Append(qBtn);
        panelQuery.Children().Append(queryOutBox);
        Border cardQuery = MakeCard(panelQuery);

        // Panel 2: Create User
        StackPanel panelCreate;
        panelCreate.Spacing(12);
        panelCreate.Children().Append(MakeSectionTitle(L"添加新本地用户"));
        TextBox newUserBox{ nullptr };
        panelCreate.Children().Append(MakeLabeledInput(L"新用户名", L"例如 SecAuditUser", L"", newUserBox));

        StackPanel passPanel;
        passPanel.Spacing(6);
        TextBlock passLbl;
        passLbl.Text(L"登录密码 (留空则创建无密码账户，建议符合系统复杂度要求)");
        passLbl.FontSize(13);
        passLbl.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
        PasswordBox newPassBox;
        newPassBox.PlaceholderText(L"输入新用户密码");
        passPanel.Children().Append(passLbl);
        passPanel.Children().Append(newPassBox);
        panelCreate.Children().Append(passPanel);

        CheckBox adminCheck;
        adminCheck.Content(box_value(L"同时将该用户加入本地管理员组 (Administrators)"));
        panelCreate.Children().Append(adminCheck);

        Button createBtn = MakeAccentButton(L"\uE8FA", L"创建本地用户");
        createBtn.Click([ctx, newUserBox, newPassBox, adminCheck, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring user = core::Trim(newUserBox.Text().c_str());
            std::wstring pass(newPassBox.Password().c_str());
            bool asAdmin = adminCheck.IsChecked().Value();
            if (user.empty())
            {
                SetFeedback(feedbackHost, L"用户名不能为空", L"请输入要创建的新用户名。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(
                L"5_user_manager.bat",
                L"05 创建用户: " + user,
                { L"3", user, pass, asAdmin ? L"Y" : L"N" },
                false,
                [weakRoot, feedbackHost, user](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"创建成功", L"本地用户 [" + user + L"] 已创建完成。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"创建失败 (退出码 " + std::to_wstring(code) + L")", L"请检查管理员权限及密码复杂度策略。", InfoBarSeverity::Error);
                    }
                });
        });
        panelCreate.Children().Append(createBtn);
        Border cardCreate = MakeCard(panelCreate);
        cardCreate.Visibility(Visibility::Collapsed);

        // Panel 3: Password & Active Status
        StackPanel panelSec;
        panelSec.Spacing(16);

        StackPanel chPassPart;
        chPassPart.Spacing(10);
        chPassPart.Children().Append(MakeSectionTitle(L"修改用户密码"));
        TextBox cpUserBox{ nullptr };
        chPassPart.Children().Append(MakeLabeledInput(L"目标用户名", L"输入要修改密码的账户名", L"", cpUserBox));
        PasswordBox cpPassBox;
        cpPassBox.Header(box_value(L"新密码 (留空则重置为空密码)"));
        cpPassBox.PlaceholderText(L"输入新密码");
        chPassPart.Children().Append(cpPassBox);
        Button cpBtn = MakeAccentButton(L"\uE8D7", L"更新账户密码");
        cpBtn.Click([ctx, cpUserBox, cpPassBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring user = core::Trim(cpUserBox.Text().c_str());
            std::wstring pass(cpPassBox.Password().c_str());
            if (user.empty())
            {
                SetFeedback(feedbackHost, L"用户名不能为空", L"请输入要修改密码的用户名。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(L"5_user_manager.bat", L"05 修改密码: " + user, { L"5", user, pass }, false,
                [weakRoot, feedbackHost, user](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"密码已更新", L"用户 [" + user + L"] 密码修改成功。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"改密失败 (退出码 " + std::to_wstring(code) + L")", L"请确认管理员权限与系统密码策略。", InfoBarSeverity::Error);
                    }
                });
        });
        chPassPart.Children().Append(cpBtn);
        panelSec.Children().Append(chPassPart);

        MenuFlyoutSeparator sep;
        panelSec.Children().Append(sep);

        StackPanel actPart;
        actPart.Spacing(10);
        actPart.Children().Append(MakeSectionTitle(L"启用或禁用用户账户 (/active:yes | no)"));
        TextBox actUserBox{ nullptr };
        actPart.Children().Append(MakeLabeledInput(L"目标用户名", L"例如 Guest 或业务账号", L"", actUserBox));
        ComboBox actCombo;
        actCombo.Header(box_value(L"目标状态"));
        actCombo.Items().Append(box_value(L"[1] 启用该账户 (/active:yes)"));
        actCombo.Items().Append(box_value(L"[2] 禁用该账户 (/active:no)"));
        actCombo.SelectedIndex(0);
        actCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        actPart.Children().Append(actCombo);

        Button actBtn = MakeStandardButton(L"\uE72E", L"切换账户激活状态");
        actBtn.Click([ctx, actUserBox, actCombo, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring user = core::Trim(actUserBox.Text().c_str());
            if (user.empty())
            {
                SetFeedback(feedbackHost, L"用户名不能为空", L"请输入要切换状态的用户名。", InfoBarSeverity::Error);
                return;
            }
            std::wstring flag = (actCombo.SelectedIndex() == 1) ? L"2" : L"1";
            ctx->runModule(L"5_user_manager.bat", L"05 账户启停: " + user, { L"6", user, flag }, false,
                [weakRoot, feedbackHost, user](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"状态已更新", L"用户 [" + user + L"] 激活状态已切换。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"更新失败 (退出码 " + std::to_wstring(code) + L")", L"请检查用户名与管理员权限。", InfoBarSeverity::Error);
                    }
                });
        });
        actPart.Children().Append(actBtn);
        panelSec.Children().Append(actPart);

        Border cardSec = MakeCard(panelSec);
        cardSec.Visibility(Visibility::Collapsed);

        // Panel 4: Delete User
        StackPanel panelDel;
        panelDel.Spacing(12);
        panelDel.Children().Append(MakeSectionTitle(L"删除本地用户账户"));
        panelDel.Children().Append(MakeInfoBar(L"高危账户操作警告", L"删除本地用户将永久移除该账户及相关安全配置，切勿删除当前正在运行 SSH 会话的管理员账户。", InfoBarSeverity::Warning));

        TextBox delUserBox{ nullptr };
        panelDel.Children().Append(MakeLabeledInput(L"待删除用户名", L"输入要永久删除的本地账户名", L"", delUserBox));
        Button delBtn = MakeDangerButton(L"\uE74D", L"永久删除该账户");
        delBtn.Click([ctx, delUserBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            std::wstring user = core::Trim(delUserBox.Text().c_str());
            if (user.empty())
            {
                SetFeedback(feedbackHost, L"用户名不能为空", L"请输入要删除的本地账户名。", InfoBarSeverity::Error);
                co_return;
            }
            bool ok = co_await ctx->showConfirmDialog(
                L"高危确认：永久删除账户",
                L"确定要永久删除本地用户 [" + user + L"] 吗？此操作不可撤销。",
                L"确认删除",
                true);
            if (!ok)
            {
                co_return;
            }
            if (auto alive = weakRoot.get(); !alive)
            {
                co_return;
            }
            ctx->runModule(L"5_user_manager.bat", L"05 删除用户: " + user, { L"4", user, L"Y" }, false,
                [weakRoot, feedbackHost, user](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetFeedback(feedbackHost, L"删除成功", L"本地用户 [" + user + L"] 已被永久删除。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetFeedback(feedbackHost, L"删除失败 (退出码 " + std::to_wstring(code) + L")", L"请检查账户是否存在及管理员特权。", InfoBarSeverity::Error);
                    }
                });
        });
        panelDel.Children().Append(delBtn);
        Border cardDel = MakeCard(panelDel);
        cardDel.Visibility(Visibility::Collapsed);

        auto selectTab = [tabQuery, tabCreate, tabSec, tabDel, cardQuery, cardCreate, cardSec, cardDel](int idx)
        {
            auto accentStyle = TryGetAppStyle(L"AccentButtonStyle");
            Button tabs[] = { tabQuery, tabCreate, tabSec, tabDel };
            Border cards[] = { cardQuery, cardCreate, cardSec, cardDel };
            for (int i = 0; i < 4; ++i)
            {
                cards[i].Visibility(i == idx ? Visibility::Visible : Visibility::Collapsed);
                if (i == idx && accentStyle != nullptr)
                {
                    tabs[i].Style(accentStyle);
                }
                else
                {
                    tabs[i].ClearValue(FrameworkElement::StyleProperty());
                }
            }
        };

        tabQuery.Click([selectTab](IInspectable const&, RoutedEventArgs const&) { selectTab(0); });
        tabCreate.Click([selectTab](IInspectable const&, RoutedEventArgs const&) { selectTab(1); });
        tabSec.Click([selectTab](IInspectable const&, RoutedEventArgs const&) { selectTab(2); });
        tabDel.Click([selectTab](IInspectable const&, RoutedEventArgs const&) { selectTab(3); });

        root.Children().Append(cardQuery);
        root.Children().Append(cardCreate);
        root.Children().Append(cardSec);
        root.Children().Append(cardDel);
        return root;
    }
}
