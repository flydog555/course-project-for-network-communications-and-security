#include "pch.h"
#include "Views/NetworkModulesView.h"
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
        std::wstring ModeBadgeNet(std::shared_ptr<AppContext> const& ctx)
        {
            auto s = ctx->config->Settings();
            return s.remoteMode ? (L"远程 SSH · " + s.remoteHost) : L"本机执行模式";
        }

        void SetNetFeedback(StackPanel const& host, std::wstring const& title, std::wstring const& msg, InfoBarSeverity sev)
        {
            host.Children().Clear();
            host.Children().Append(MakeInfoBar(title, msg, sev));
            host.Visibility(Visibility::Visible);
        }

        Button MakeExtBtnNet(std::shared_ptr<AppContext> const& ctx, wchar_t const* file, bool askAdmin = false)
        {
            Button btn = MakeStandardButton(L"\uE756", L"在外部终端交互运行");
            std::wstring f(file);
            btn.Click([ctx, f, askAdmin](IInspectable const&, RoutedEventArgs const&)
            {
                ctx->launchExternalModule(f, askAdmin);
            });
            return btn;
        }

        InfoBar BuildNetNonAdminBanner(std::shared_ptr<AppContext> const& ctx, wchar_t const* moduleFile)
        {
            InfoBar bar = MakeInfoBar(
                L"当前客户端未以管理员身份运行",
                L"本地静态绑定 ARP、注册计划任务或重新注册 DNS 建议具备管理员权限，可点击右侧按钮以提权终端运行。",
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

        std::wstring FormatAlignedCsvPreview(std::filesystem::path const& csvPath, size_t maxRows, size_t& outTotalRows)
        {
            outTotalRows = 0;
            std::wstring raw = core::ReadTextFileAuto(csvPath);
            if (raw.empty())
            {
                return {};
            }
            auto lines = core::SplitLines(raw);
            if (lines.empty())
            {
                return {};
            }
            if (lines.size() > 1)
            {
                outTotalRows = lines.size() - 1;
            }

            std::vector<std::vector<std::wstring>> rows;
            size_t const limit = std::min<size_t>(lines.size(), maxRows + 1);
            size_t colCount = 0;
            for (size_t i = 0; i < limit; ++i)
            {
                auto parsed = core::ParseCsvLine(lines[i]);
                colCount = std::max(colCount, parsed.size());
                rows.push_back(std::move(parsed));
            }
            if (colCount == 0)
            {
                return {};
            }

            std::vector<size_t> widths(colCount, 6);
            for (auto const& r : rows)
            {
                for (size_t c = 0; c < r.size(); ++c)
                {
                    widths[c] = std::min<size_t>(38, std::max(widths[c], r[c].size() + 2));
                }
            }

            std::wostringstream oss;
            for (size_t r = 0; r < rows.size(); ++r)
            {
                for (size_t c = 0; c < colCount; ++c)
                {
                    std::wstring val = (c < rows[r].size()) ? rows[r][c] : L"";
                    oss << val;
                    size_t pad = (widths[c] > val.size()) ? (widths[c] - val.size()) : 2;
                    oss << std::wstring(pad, L' ');
                }
                oss << L"\r\n";
                if (r == 0)
                {
                    size_t totalW = 0;
                    for (size_t w : widths) totalW += w;
                    oss << std::wstring(std::min<size_t>(totalW, 120), L'-') << L"\r\n";
                }
            }
            if (outTotalRows > maxRows)
            {
                oss << L"\r\n... 仅预览前 " << maxRows << L" 条，共 " << outTotalRows << L" 条记录（完整内容请点击「前往报表浏览器」查看）。";
            }
            return oss.str();
        }

        std::optional<core::ReportEntry> FindLatestCsvReport(
            std::shared_ptr<AppContext> const& ctx,
            std::wstring_view category)
        {
            for (auto const& r : ctx->config->ScanReports())
            {
                if (r.category == category && r.extension == L"CSV")
                {
                    return r;
                }
            }
            return std::nullopt;
        }

        void PopulateCsvPreview(
            core::ReportEntry const& entry,
            std::wstring_view labelPrefix,
            std::wstring_view unitLabel,
            TextBlock const& summaryLbl,
            TextBox const& csvPreview,
            size_t& outTotalRows)
        {
            std::wstring formatted = FormatAlignedCsvPreview(entry.fullPath, 200, outTotalRows);
            csvPreview.Text(formatted);
            summaryLbl.Text(std::wstring(labelPrefix) + entry.filename +
                            L"  |  " + std::wstring(unitLabel) + L"：" + std::to_wstring(outTotalRows) +
                            L"  |  时间：" + entry.modifiedTimeStr);
        }

        void HandleReportExportFinished(
            std::shared_ptr<AppContext> const& ctx,
            int code,
            std::wstring const& fullOutput,
            std::wstring_view category,
            std::wstring_view unitLabel,
            std::optional<core::ReportEntry> const& prevCsv,
            StackPanel const& feedbackHost,
            TextBlock const& summaryLbl,
            TextBox const& csvPreview,
            std::wstring_view failHint)
        {
            if (code != 0)
            {
                SetNetFeedback(feedbackHost, L"导出失败 (退出码 " + std::to_wstring(code) + L")", std::wstring(failHint), InfoBarSeverity::Error);
                return;
            }

            auto latestCsv = FindLatestCsvReport(ctx, category);
            bool const hasNewFile = latestCsv.has_value() &&
                (!prevCsv.has_value() ||
                 latestCsv->filename != prevCsv->filename ||
                 latestCsv->rawWriteTime > prevCsv->rawWriteTime);
            bool const syncWarned = fullOutput.find(L"[警告] 远程报表同步失败") != std::wstring::npos ||
                                    fullOutput.find(L"scp:") != std::wstring::npos;

            if (hasNewFile)
            {
                size_t totalRows = 0;
                PopulateCsvPreview(*latestCsv, L"最新文件：", unitLabel, summaryLbl, csvPreview, totalRows);
                if (syncWarned)
                {
                    SetNetFeedback(
                        feedbackHost,
                        L"已生成部分报表（同步存在告警）",
                        L"已载入 [" + latestCsv->filename + L"]，但部分文件同步告警，请检查下方终端日志。",
                        InfoBarSeverity::Warning);
                }
                else
                {
                    SetNetFeedback(
                        feedbackHost,
                        L"导出与同步成功",
                        L"已生成并载入 [" + latestCsv->filename + L"]（共 " + std::to_wstring(totalRows) + L" 条）。",
                        InfoBarSeverity::Success);
                }
            }
            else if (syncWarned)
            {
                SetNetFeedback(
                    feedbackHost,
                    L"远程导出已完成，但报表同步失败",
                    L"目标机已执行完成，但未能将新报表拉取到本地 output\\reports\\，请查看下方终端日志。",
                    InfoBarSeverity::Warning);
            }
            else if (latestCsv.has_value())
            {
                size_t totalRows = 0;
                PopulateCsvPreview(*latestCsv, L"最新文件：", unitLabel, summaryLbl, csvPreview, totalRows);
                SetNetFeedback(
                    feedbackHost,
                    L"脚本已完成",
                    L"未检测到比之前更新的 CSV 文件，当前预览为 [" + latestCsv->filename + L"]。",
                    InfoBarSeverity::Warning);
            }
            else
            {
                SetNetFeedback(feedbackHost, L"脚本已完成", L"未在 output\\reports\\ 检测到新 CSV 文件。", InfoBarSeverity::Warning);
            }
        }
    }

    // =========================================================================
    // Module 06: 6_arp_bind.bat
    // =========================================================================
    UIElement BuildModule06View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE839",
            L"模块 06 · IP-MAC 静态绑定 (ARP 防御)",
            L"对应脚本：modules\\6_arp_bind.bat (netsh interface ipv4 / arp -s)",
            ModeBadgeNet(ctx)));

        if (!s.remoteMode && !ctx->config->IsProcessElevated())
        {
            root.Children().Append(BuildNetNonAdminBanner(ctx, L"6_arp_bind.bat"));
        }

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        // Highlighted Security Card: One-click Auto Gateway Bind
        StackPanel gwCard;
        gwCard.Spacing(10);
        gwCard.Children().Append(MakeSectionTitle(L"一键自动检测并绑定当前默认网关"));
        gwCard.Children().Append(MakeCaption(L"自动探测默认网关 IP、发起 ICMP 刷新 ARP 缓存并提取网关物理 MAC，随后通过 netsh / arp -s 固化为静态条目，有效免疫局域网 ARP 欺骗与中间人劫持。"));

        StackPanel gwBtns;
        gwBtns.Orientation(Orientation::Horizontal);
        gwBtns.Spacing(10);
        Button gwBindBtn = MakeAccentButton(L"\uEA18", L"一键固化默认网关绑定");
        Button extBtn = MakeExtBtnNet(ctx, L"6_arp_bind.bat", !s.remoteMode);
        gwBtns.Children().Append(gwBindBtn);
        gwBtns.Children().Append(extBtn);
        gwCard.Children().Append(gwBtns);

        gwBindBtn.Click([ctx, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            SetNetFeedback(feedbackHost, L"正在绑定默认网关", L"正在探测默认网关并执行静态固化...", InfoBarSeverity::Informational);
            ctx->runModule(L"6_arp_bind.bat", L"06 一键绑定默认网关", { L"4" }, false,
                [weakRoot, feedbackHost](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive)
                    {
                        return;
                    }
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"网关静态绑定完成", L"默认网关已固化为静态 ARP 映射，已具备 ARP 欺骗免疫保护。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"自动绑定未成功 (退出码 " + std::to_wstring(code) + L")", L"请检查管理员权限、网关可达性或改用下方手动绑定。", InfoBarSeverity::Error);
                    }
                });
        });
        root.Children().Append(MakeCard(gwCard));

        // Manual Static Bind + Unbind Grid (2 columns)
        Grid twoCol;
        twoCol.ColumnSpacing(12);
        ColumnDefinition tc0, tc1;
        tc0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        tc1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        twoCol.ColumnDefinitions().Append(tc0);
        twoCol.ColumnDefinitions().Append(tc1);

        // Left: Manual Bind
        StackPanel bindCard;
        bindCard.Spacing(10);
        bindCard.Children().Append(MakeSectionTitle(L"手动添加静态 IP-MAC 绑定"));
        TextBox bindIpBox{ nullptr };
        TextBox bindMacBox{ nullptr };
        TextBox bindIfaceBox{ nullptr };
        bindCard.Children().Append(MakeLabeledInput(L"目标 IP 地址", L"例如 192.168.1.1", L"", bindIpBox));
        bindCard.Children().Append(MakeLabeledInput(L"物理 MAC 地址", L"例如 00-11-22-33-44-55", L"", bindMacBox));
        bindCard.Children().Append(MakeLabeledInput(L"网络接口名称", L"以太网 或 WLAN", L"以太网", bindIfaceBox));

        StackPanel ifaceQuick1;
        ifaceQuick1.Orientation(Orientation::Horizontal);
        ifaceQuick1.Spacing(8);
        Button qEth1 = MakeStandardButton(nullptr, L"以太网");
        Button qWlan1 = MakeStandardButton(nullptr, L"WLAN");
        qEth1.Click([bindIfaceBox](IInspectable const&, RoutedEventArgs const&) { bindIfaceBox.Text(L"以太网"); });
        qWlan1.Click([bindIfaceBox](IInspectable const&, RoutedEventArgs const&) { bindIfaceBox.Text(L"WLAN"); });
        ifaceQuick1.Children().Append(qEth1);
        ifaceQuick1.Children().Append(qWlan1);
        bindCard.Children().Append(ifaceQuick1);

        Button doBindBtn = MakeAccentButton(L"\uE74E", L"执行静态绑定");
        doBindBtn.Click([ctx, bindIpBox, bindMacBox, bindIfaceBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring ip = core::Trim(bindIpBox.Text().c_str());
            std::wstring mac = core::Trim(bindMacBox.Text().c_str());
            std::wstring iface = core::Trim(bindIfaceBox.Text().c_str());
            if (iface.empty()) iface = L"以太网";
            if (ip.empty() || mac.empty())
            {
                SetNetFeedback(feedbackHost, L"参数不完整", L"目标 IP 与 MAC 地址均不能为空。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(L"6_arp_bind.bat", L"06 手动静态绑定: " + ip, { L"1", ip, mac, iface }, false,
                [weakRoot, feedbackHost, ip, mac](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"绑定成功", L"已添加静态映射 " + ip + L" -> " + mac + L"。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"绑定失败 (退出码 " + std::to_wstring(code) + L")", L"请确认管理员权限及接口名称是否存在。", InfoBarSeverity::Error);
                    }
                });
        });
        bindCard.Children().Append(doBindBtn);
        Border leftBorder = MakeCard(bindCard);
        Grid::SetColumn(leftBorder, 0);
        twoCol.Children().Append(leftBorder);

        // Right: Unbind
        StackPanel unbindCard;
        unbindCard.Spacing(10);
        unbindCard.Children().Append(MakeSectionTitle(L"解除静态 IP-MAC 绑定"));
        TextBox delIpBox{ nullptr };
        TextBox delIfaceBox{ nullptr };
        unbindCard.Children().Append(MakeLabeledInput(L"待解除绑定的目标 IP", L"例如 192.168.1.1", L"", delIpBox));
        unbindCard.Children().Append(MakeLabeledInput(L"网络接口名称", L"以太网 或 WLAN", L"以太网", delIfaceBox));

        StackPanel ifaceQuick2;
        ifaceQuick2.Orientation(Orientation::Horizontal);
        ifaceQuick2.Spacing(8);
        Button qEth2 = MakeStandardButton(nullptr, L"以太网");
        Button qWlan2 = MakeStandardButton(nullptr, L"WLAN");
        qEth2.Click([delIfaceBox](IInspectable const&, RoutedEventArgs const&) { delIfaceBox.Text(L"以太网"); });
        qWlan2.Click([delIfaceBox](IInspectable const&, RoutedEventArgs const&) { delIfaceBox.Text(L"WLAN"); });
        ifaceQuick2.Children().Append(qEth2);
        ifaceQuick2.Children().Append(qWlan2);
        unbindCard.Children().Append(ifaceQuick2);

        Button doUnbindBtn = MakeStandardButton(L"\uE74D", L"解除静态绑定 (恢复动态)");
        doUnbindBtn.Click([ctx, delIpBox, delIfaceBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring ip = core::Trim(delIpBox.Text().c_str());
            std::wstring iface = core::Trim(delIfaceBox.Text().c_str());
            if (iface.empty()) iface = L"以太网";
            if (ip.empty())
            {
                SetNetFeedback(feedbackHost, L"IP 不能为空", L"请输入要解除静态绑定的目标 IP 地址。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(L"6_arp_bind.bat", L"06 解除 ARP 绑定: " + ip, { L"3", ip, iface }, false,
                [weakRoot, feedbackHost, ip](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"已解除绑定", L"IP [" + ip + L"] 已恢复动态 ARP 学习。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"解除返回码 " + std::to_wstring(code), L"请查看终端输出确认条目是否存在。", InfoBarSeverity::Warning);
                    }
                });
        });
        unbindCard.Children().Append(doUnbindBtn);
        Border rightBorder = MakeCard(unbindCard);
        Grid::SetColumn(rightBorder, 1);
        twoCol.Children().Append(rightBorder);
        root.Children().Append(twoCol);

        // View ARP Cache Card
        StackPanel arpViewCard;
        arpViewCard.Spacing(10);
        arpViewCard.Children().Append(MakeSectionTitle(L"查看当前 ARP 映射表与绑定状态 (arp -a)"));
        TextBox arpPreviewBox;
        arpPreviewBox.IsReadOnly(true);
        arpPreviewBox.AcceptsReturn(true);
        arpPreviewBox.TextWrapping(TextWrapping::NoWrap);
        arpPreviewBox.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        arpPreviewBox.FontSize(12);
        arpPreviewBox.MinHeight(140);
        arpPreviewBox.MaxHeight(260);
        arpPreviewBox.PlaceholderText(L"点击下方按钮查询当前系统 ARP 缓存表（Static 为静态绑定，Dynamic 为动态学习）...");

        Button viewArpBtn = MakeAccentButton(L"\uE8A5", L"读取当前 ARP 映射表");
        viewArpBtn.Click([ctx, arpPreviewBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->runModule(L"6_arp_bind.bat", L"06 查看 ARP 映射表", { L"2" }, false,
                [weakRoot, arpPreviewBox, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    arpPreviewBox.Text(out);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"查询完成", L"当前 ARP 映射表已刷新。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"查询返回码 " + std::to_wstring(code), L"详见终端输出。", InfoBarSeverity::Warning);
                    }
                });
        });
        arpViewCard.Children().Append(viewArpBtn);
        arpViewCard.Children().Append(arpPreviewBox);
        root.Children().Append(MakeCard(arpViewCard));

        return root;
    }

    // =========================================================================
    // Module 07: 7_net_status.bat
    // =========================================================================
    UIElement BuildModule07View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        root.Children().Append(MakePageHeader(
            L"\uE9D2",
            L"模块 07 · 网络连接审计与导出",
            L"对应脚本：modules\\7_net_status.bat (netstat -ano 导出 TXT + CSV)",
            ModeBadgeNet(ctx)));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        StackPanel configCard;
        configCard.Spacing(12);
        configCard.Children().Append(MakeSectionTitle(L"选择网络连接审计导出模式"));

        ComboBox modeCombo;
        modeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        modeCombo.Items().Append(box_value(L"[1] 导出全部网络连接与监听端口 (标准模式: TCP + UDP)"));
        modeCombo.Items().Append(box_value(L"[2] 仅导出正在监听的端口 (安全审计: LISTENING 状态)"));
        modeCombo.Items().Append(box_value(L"[3] 仅导出已建立的外联活动会话 (网络排查: ESTABLISHED 状态)"));
        modeCombo.Items().Append(box_value(L"[4] 自定义筛选指定端口或 IP (如 443 或 192.168)"));
        modeCombo.SelectedIndex(0);
        configCard.Children().Append(modeCombo);

        TextBox kwBox{ nullptr };
        StackPanel kwWrap = MakeLabeledInput(L"筛选关键词 (端口或 IP 片段)", L"例如 443、80 或 192.168", L"", kwBox);
        kwWrap.Visibility(Visibility::Collapsed);
        configCard.Children().Append(kwWrap);

        modeCombo.SelectionChanged([modeCombo, kwWrap](IInspectable const&, SelectionChangedEventArgs const&)
        {
            kwWrap.Visibility(modeCombo.SelectedIndex() == 3 ? Visibility::Visible : Visibility::Collapsed);
        });

        StackPanel btnRow;
        btnRow.Orientation(Orientation::Horizontal);
        btnRow.Spacing(10);
        Button exportBtn = MakeAccentButton(L"\uE9D2", L"抓取并导出 TXT + CSV 报表");
        Button extBtn = MakeExtBtnNet(ctx, L"7_net_status.bat");
        btnRow.Children().Append(exportBtn);
        btnRow.Children().Append(extBtn);
        configCard.Children().Append(btnRow);
        root.Children().Append(MakeCard(configCard));

        // Preview Card
        StackPanel previewCard;
        previewCard.Spacing(10);
        previewCard.Children().Append(MakeSectionTitle(L"最新导出报表即时预览"));

        TextBlock summaryLbl = MakeCaption(L"尚未执行导出，点击上方按钮抓取并自动回传最新网络状态 CSV 报表。");
        TextBox csvPreview;
        csvPreview.IsReadOnly(true);
        csvPreview.AcceptsReturn(true);
        csvPreview.TextWrapping(TextWrapping::NoWrap);
        csvPreview.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        csvPreview.FontSize(12);
        csvPreview.MinHeight(180);
        csvPreview.MaxHeight(340);

        StackPanel previewBtns;
        previewBtns.Orientation(Orientation::Horizontal);
        previewBtns.Spacing(10);
        Button openDirBtn = MakeStandardButton(L"\uE8B7", L"打开报表目录");
        Button goReportsBtn = MakeStandardButton(L"\uE8A5", L"前往报表浏览器");
        openDirBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            core::BatchRunner::OpenInExplorer(ctx->config->ReportsDir(), false);
        });
        goReportsBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->navigateTo(L"reports");
        });
        previewBtns.Children().Append(openDirBtn);
        previewBtns.Children().Append(goReportsBtn);

        previewCard.Children().Append(summaryLbl);
        previewCard.Children().Append(csvPreview);
        previewCard.Children().Append(previewBtns);
        root.Children().Append(MakeCard(previewCard));

        if (auto existingCsv = FindLatestCsvReport(ctx, L"网络报表"))
        {
            size_t totalRows = 0;
            PopulateCsvPreview(*existingCsv, L"最近本地文件：", L"记录数", summaryLbl, csvPreview, totalRows);
        }

        exportBtn.Click([ctx, modeCombo, kwBox, feedbackHost, summaryLbl, csvPreview, exportBtn, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            int idx = modeCombo.SelectedIndex();
            std::wstring modeStr = std::to_wstring(idx + 1);
            std::vector<std::wstring> inputs{ modeStr };
            if (idx == 3)
            {
                std::wstring kw = core::Trim(kwBox.Text().c_str());
                if (kw.empty())
                {
                    SetNetFeedback(feedbackHost, L"筛选关键词不能为空", L"自定义筛选模式下请输入端口号或 IP 关键词。", InfoBarSeverity::Error);
                    return;
                }
                inputs.push_back(kw);
            }
            inputs.push_back(L"N"); // Do not print full report to batch stdout

            auto prevCsv = FindLatestCsvReport(ctx, L"网络报表");
            exportBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在导出网络报表", L"正在执行 netstat -ano 并生成 TXT/CSV 双格式报表...", InfoBarSeverity::Informational);

            ctx->runModule(L"7_net_status.bat", L"07 导出网络状态报表", inputs, true,
                [ctx, weakRoot, exportBtn, feedbackHost, summaryLbl, csvPreview, prevCsv](int code, std::wstring const& fullOutput)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    exportBtn.IsEnabled(true);
                    HandleReportExportFinished(
                        ctx, code, fullOutput, L"网络报表", L"记录数", prevCsv, feedbackHost, summaryLbl, csvPreview,
                        L"请检查目标机权限、网络或自定义关键字是否无匹配项。");
                });
        });

        return root;
    }

    // =========================================================================
    // Module 08: 8_schedule_task.bat
    // =========================================================================
    UIElement BuildModule08View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE823",
            L"模块 08 · 定时计划任务调度",
            L"对应脚本：modules\\8_schedule_task.bat (schtasks /create /query /run /delete)",
            ModeBadgeNet(ctx)));

        if (!s.remoteMode && !ctx->config->IsProcessElevated())
        {
            root.Children().Append(BuildNetNonAdminBanner(ctx, L"8_schedule_task.bat"));
        }

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        // Card 1: Create Task
        StackPanel createCard;
        createCard.Spacing(12);
        createCard.Children().Append(MakeSectionTitle(L"创建自动化定时计划任务 (/rl HIGHEST)"));

        Grid cGrid;
        cGrid.ColumnSpacing(12);
        ColumnDefinition cc0, cc1;
        cc0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        cc1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        cGrid.ColumnDefinitions().Append(cc0);
        cGrid.ColumnDefinitions().Append(cc1);

        TextBox tNameBox{ nullptr };
        TextBox tRunBox{ nullptr };
        auto pName = MakeLabeledInput(L"任务唯一标识名称", L"例如 SecTask_Report", L"", tNameBox);
        auto pRun = MakeLabeledInput(L"程序完整路径或命令", L"例如 C:\\Windows\\System32\\calc.exe", L"", tRunBox);
        Grid::SetColumn(pName, 0);
        Grid::SetColumn(pRun, 1);
        cGrid.Children().Append(pName);
        cGrid.Children().Append(pRun);
        createCard.Children().Append(cGrid);

        Grid tGrid;
        tGrid.ColumnSpacing(12);
        ColumnDefinition tc0, tc1;
        tc0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        tc1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        tGrid.ColumnDefinitions().Append(tc0);
        tGrid.ColumnDefinitions().Append(tc1);

        ComboBox scCombo;
        scCombo.Header(box_value(L"计划触发周期"));
        scCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        scCombo.Items().Append(box_value(L"[1] 仅单次执行 (ONCE)"));
        scCombo.Items().Append(box_value(L"[2] 每日定时执行 (DAILY)"));
        scCombo.Items().Append(box_value(L"[3] 每小时执行一次 (HOURLY)"));
        scCombo.Items().Append(box_value(L"[4] 系统启动时执行 (ONSTART)"));
        scCombo.Items().Append(box_value(L"[5] 用户登录时执行 (ONLOGON)"));
        scCombo.SelectedIndex(0);
        Grid::SetColumn(scCombo, 0);
        tGrid.Children().Append(scCombo);

        TextBox timeBox{ nullptr };
        StackPanel timeWrap = MakeLabeledInput(L"执行时间 (24小时制 HH:mm)", L"留空默认为当前时间后 3 分钟", L"", timeBox);
        Grid::SetColumn(timeWrap, 1);
        tGrid.Children().Append(timeWrap);
        createCard.Children().Append(tGrid);

        scCombo.SelectionChanged([scCombo, timeWrap](IInspectable const&, SelectionChangedEventArgs const&)
        {
            int idx = scCombo.SelectedIndex();
            timeWrap.Visibility((idx == 3 || idx == 4) ? Visibility::Collapsed : Visibility::Visible);
        });

        StackPanel createBtns;
        createBtns.Orientation(Orientation::Horizontal);
        createBtns.Spacing(10);
        Button createBtn = MakeAccentButton(L"\uE823", L"创建定时计划任务");
        Button extBtn = MakeExtBtnNet(ctx, L"8_schedule_task.bat", !s.remoteMode);
        createBtns.Children().Append(createBtn);
        createBtns.Children().Append(extBtn);
        createCard.Children().Append(createBtns);

        createBtn.Click([ctx, tNameBox, tRunBox, scCombo, timeBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            std::wstring name = core::Trim(tNameBox.Text().c_str());
            std::wstring runPath = core::Trim(tRunBox.Text().c_str());
            if (name.empty() || runPath.empty())
            {
                SetNetFeedback(feedbackHost, L"参数不能为空", L"请填写任务名称与执行程序完整路径。", InfoBarSeverity::Error);
                co_return;
            }
            int scIdx = scCombo.SelectedIndex();
            std::wstring scStr = std::to_wstring(scIdx + 1);
            std::vector<std::wstring> inputs{ L"1", name, runPath, scStr };
            std::wstring timeStr = core::Trim(timeBox.Text().c_str());
            if (scIdx < 3)
            {
                inputs.push_back(timeStr); // blank is allowed: script auto-calculates +3 min
            }
            inputs.push_back(L"Y");

            bool ok = co_await ctx->showConfirmDialog(
                L"确认创建计划任务",
                L"确定要注册计划任务 [" + name + L"] 吗？\n执行命令：" + runPath,
                L"确认创建",
                false);
            if (!ok) co_return;
            if (auto alive = weakRoot.get(); !alive) co_return;

            ctx->runModule(L"8_schedule_task.bat", L"08 创建计划任务: " + name, inputs, false,
                [weakRoot, feedbackHost, name](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"计划任务已创建", L"定时任务 [" + name + L"] 注册成功并生效。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"创建失败 (退出码 " + std::to_wstring(code) + L")", L"创建高权限计划任务通常需要管理员身份。", InfoBarSeverity::Error);
                    }
                });
        });

        root.Children().Append(MakeCard(createCard));

        // Card 2: Manage Existing Tasks
        StackPanel manageCard;
        manageCard.Spacing(12);
        manageCard.Children().Append(MakeSectionTitle(L"查询、立即触发或删除已有计划任务"));

        TextBox mNameBox{ nullptr };
        manageCard.Children().Append(MakeLabeledInput(L"任务标识名称 (查询时留空可列出自定义任务)", L"例如 SecTask_Report", L"", mNameBox));

        TextBox taskOutBox;
        taskOutBox.IsReadOnly(true);
        taskOutBox.AcceptsReturn(true);
        taskOutBox.TextWrapping(TextWrapping::NoWrap);
        taskOutBox.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        taskOutBox.FontSize(12);
        taskOutBox.MinHeight(140);
        taskOutBox.MaxHeight(260);
        taskOutBox.PlaceholderText(L"计划任务查询结果将显示于此...");

        StackPanel mBtns;
        mBtns.Orientation(Orientation::Horizontal);
        mBtns.Spacing(10);
        Button qTaskBtn = MakeAccentButton(L"\uE721", L"查询任务状态");
        Button runTaskBtn = MakeStandardButton(L"\uE768", L"立即触发运行");
        Button delTaskBtn = MakeDangerButton(L"\uE74D", L"删除指定任务");

        qTaskBtn.Click([ctx, mNameBox, taskOutBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring name = core::Trim(mNameBox.Text().c_str());
            ctx->runModule(L"8_schedule_task.bat", L"08 查询计划任务", { L"2", name }, false,
                [weakRoot, taskOutBox, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    taskOutBox.Text(out);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"检索完成", L"计划任务列表/详情已更新。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"未找到匹配任务 (退出码 " + std::to_wstring(code) + L")", L"请核对任务名称。", InfoBarSeverity::Warning);
                    }
                });
        });

        runTaskBtn.Click([ctx, mNameBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring name = core::Trim(mNameBox.Text().c_str());
            if (name.empty())
            {
                SetNetFeedback(feedbackHost, L"任务名称不能为空", L"立即触发运行需要指定准确的任务名称。", InfoBarSeverity::Error);
                return;
            }
            ctx->runModule(L"8_schedule_task.bat", L"08 触发任务: " + name, { L"3", name }, false,
                [weakRoot, feedbackHost, name](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"已触发启动", L"计划任务 [" + name + L"] 已立即开始运行。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"触发失败 (退出码 " + std::to_wstring(code) + L")", L"请确认任务存在及权限。", InfoBarSeverity::Error);
                    }
                });
        });

        delTaskBtn.Click([ctx, mNameBox, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            std::wstring name = core::Trim(mNameBox.Text().c_str());
            if (name.empty())
            {
                SetNetFeedback(feedbackHost, L"任务名称不能为空", L"请输入要删除的任务名称。", InfoBarSeverity::Error);
                co_return;
            }
            bool ok = co_await ctx->showConfirmDialog(
                L"确认删除计划任务",
                L"确定要彻底删除计划任务 [" + name + L"] 吗？",
                L"确认删除",
                true);
            if (!ok) co_return;
            if (auto alive = weakRoot.get(); !alive) co_return;

            ctx->runModule(L"8_schedule_task.bat", L"08 删除任务: " + name, { L"4", name, L"Y" }, false,
                [weakRoot, feedbackHost, name](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"已删除任务", L"计划任务 [" + name + L"] 已成功移除。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"删除失败 (退出码 " + std::to_wstring(code) + L")", L"请检查任务名称和管理员权限。", InfoBarSeverity::Error);
                    }
                });
        });

        mBtns.Children().Append(qTaskBtn);
        mBtns.Children().Append(runTaskBtn);
        mBtns.Children().Append(delTaskBtn);
        manageCard.Children().Append(mBtns);
        manageCard.Children().Append(taskOutBox);
        root.Children().Append(MakeCard(manageCard));

        return root;
    }

    // =========================================================================
    // Module 09: 9_flush_dns.bat
    // =========================================================================
    UIElement BuildModule09View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE72C",
            L"模块 09 · DNS 缓存管理与防投毒",
            L"对应脚本：modules\\9_flush_dns.bat (ipconfig /flushdns /displaydns /registerdns)",
            ModeBadgeNet(ctx)));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        TextBox dnsPreview;
        dnsPreview.IsReadOnly(true);
        dnsPreview.AcceptsReturn(true);
        dnsPreview.TextWrapping(TextWrapping::Wrap);
        dnsPreview.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        dnsPreview.FontSize(12);
        dnsPreview.MinHeight(180);
        dnsPreview.MaxHeight(320);
        dnsPreview.PlaceholderText(L"执行任意 DNS 维护操作后，详细输出将回显于此...");

        // 3 Side-by-Side Action Cards
        Grid grid;
        grid.ColumnSpacing(12);
        for (int i = 0; i < 3; ++i)
        {
            ColumnDefinition col;
            col.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
            grid.ColumnDefinitions().Append(col);
        }

        auto makeDnsCard = [&](wchar_t const* glyph, std::wstring const& title, std::wstring const& desc, std::wstring const& opCode, std::wstring const& btnLabel, bool accent) -> Border
        {
            StackPanel sp;
            sp.Spacing(10);

            StackPanel head;
            head.Orientation(Orientation::Horizontal);
            head.Spacing(8);
            FontIcon ic = MakeIcon(glyph, 18, true);
            head.Children().Append(ic);
            head.Children().Append(MakeSectionTitle(title));
            sp.Children().Append(head);

            TextBlock descTb = MakeCaption(desc);
            descTb.MinHeight(42);
            sp.Children().Append(descTb);

            Button btn = accent ? MakeAccentButton(glyph, btnLabel) : MakeStandardButton(glyph, btnLabel);
            btn.HorizontalAlignment(HorizontalAlignment::Stretch);
            btn.Click([ctx, opCode, title, dnsPreview, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&)
            {
                SetNetFeedback(feedbackHost, L"正在执行", L"正在运行 [" + title + L"] ...", InfoBarSeverity::Informational);
                ctx->runModule(L"9_flush_dns.bat", L"09 " + title, { opCode }, false,
                    [weakRoot, dnsPreview, feedbackHost, title](int code, std::wstring const& out)
                    {
                        if (auto alive = weakRoot.get(); !alive) return;
                        dnsPreview.Text(out);
                        if (code == 0)
                        {
                            SetNetFeedback(feedbackHost, L"执行成功", L"[" + title + L"] 已顺利完成。", InfoBarSeverity::Success);
                        }
                        else
                        {
                            SetNetFeedback(feedbackHost, L"执行返回码 " + std::to_wstring(code), L"深度重置 (registerdns) 建议以管理员权限执行。", InfoBarSeverity::Warning);
                        }
                    });
            });
            sp.Children().Append(btn);
            return MakeCard(sp, 16.0);
        };

        Border c1 = makeDnsCard(L"\uE72C", L"立即刷新 DNS 缓存", L"执行 ipconfig /flushdns 清空本地过期解析与潜在 DNS 投毒污染条目。", L"1", L"刷新 DNS 缓存", true);
        Border c2 = makeDnsCard(L"\uE8A5", L"查看当前 DNS 缓存", L"执行 ipconfig /displaydns 检索当前客户端内存中的所有 DNS 解析记录。", L"2", L"查看缓存条目", false);
        Border c3 = makeDnsCard(L"\uE895", L"深度重置并重新注册", L"依次执行 /flushdns 与 /registerdns，向 DNS 服务器重新注册主机名与 IP。", L"3", L"深度重置注册", false);

        Grid::SetColumn(c1, 0);
        Grid::SetColumn(c2, 1);
        Grid::SetColumn(c3, 2);
        grid.Children().Append(c1);
        grid.Children().Append(c2);
        grid.Children().Append(c3);
        root.Children().Append(grid);

        StackPanel outCard;
        outCard.Spacing(10);
        Grid outHead;
        ColumnDefinition oc0, oc1;
        oc0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        oc1.Width(GridLengthHelper::Auto());
        outHead.ColumnDefinitions().Append(oc0);
        outHead.ColumnDefinitions().Append(oc1);
        TextBlock outTitle = MakeSectionTitle(L"DNS 操作回显预览");
        Grid::SetColumn(outTitle, 0);
        outHead.Children().Append(outTitle);
        Button extBtn = MakeExtBtnNet(ctx, L"9_flush_dns.bat", !s.remoteMode);
        Grid::SetColumn(extBtn, 1);
        outHead.Children().Append(extBtn);
        outCard.Children().Append(outHead);
        outCard.Children().Append(dnsPreview);
        root.Children().Append(MakeCard(outCard));

        return root;
    }

    // =========================================================================
    // Module 10: 10_export_process.bat
    // =========================================================================
    UIElement BuildModule10View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        root.Children().Append(MakePageHeader(
            L"\uE8FD",
            L"模块 10 · 进程状态结构化导出",
            L"对应脚本：modules\\10_export_process.bat (tasklist /fo table & csv)",
            ModeBadgeNet(ctx)));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        StackPanel cfgCard;
        cfgCard.Spacing(12);
        cfgCard.Children().Append(MakeSectionTitle(L"选择进程信息导出模式"));

        ComboBox modeCombo;
        modeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        modeCombo.Items().Append(box_value(L"[1] 导出标准进程信息 (映像名 / PID / 会话 / 内存使用)"));
        modeCombo.Items().Append(box_value(L"[2] 导出安全审计详细进程信息 (/v 含所属用户 / CPU 时间 / 窗口标题)"));
        modeCombo.Items().Append(box_value(L"[3] 按进程映像名筛选导出 (支持通配符 *，如 svchost.exe)"));
        modeCombo.SelectedIndex(0);
        cfgCard.Children().Append(modeCombo);

        TextBox filterBox{ nullptr };
        StackPanel filterWrap = MakeLabeledInput(L"筛选进程映像名", L"例如 svchost.exe 或 cmd*", L"", filterBox);
        filterWrap.Visibility(Visibility::Collapsed);
        cfgCard.Children().Append(filterWrap);

        modeCombo.SelectionChanged([modeCombo, filterWrap](IInspectable const&, SelectionChangedEventArgs const&)
        {
            filterWrap.Visibility(modeCombo.SelectedIndex() == 2 ? Visibility::Visible : Visibility::Collapsed);
        });

        StackPanel btnRow;
        btnRow.Orientation(Orientation::Horizontal);
        btnRow.Spacing(10);
        Button exportBtn = MakeAccentButton(L"\uE8FD", L"导出进程报表 (TXT + CSV)");
        Button extBtn = MakeExtBtnNet(ctx, L"10_export_process.bat");
        btnRow.Children().Append(exportBtn);
        btnRow.Children().Append(extBtn);
        cfgCard.Children().Append(btnRow);
        root.Children().Append(MakeCard(cfgCard));

        // Preview Card
        StackPanel previewCard;
        previewCard.Spacing(10);
        previewCard.Children().Append(MakeSectionTitle(L"最新进程报表即时预览"));

        TextBlock summaryLbl = MakeCaption(L"尚未执行导出，点击上方按钮抓取并自动同步最新 Process_Report_*.csv。");
        TextBox csvPreview;
        csvPreview.IsReadOnly(true);
        csvPreview.AcceptsReturn(true);
        csvPreview.TextWrapping(TextWrapping::NoWrap);
        csvPreview.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        csvPreview.FontSize(12);
        csvPreview.MinHeight(180);
        csvPreview.MaxHeight(340);

        StackPanel previewBtns;
        previewBtns.Orientation(Orientation::Horizontal);
        previewBtns.Spacing(10);
        Button openDirBtn = MakeStandardButton(L"\uE8B7", L"打开报表目录");
        Button goReportsBtn = MakeStandardButton(L"\uE8A5", L"前往报表浏览器");
        openDirBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            core::BatchRunner::OpenInExplorer(ctx->config->ReportsDir(), false);
        });
        goReportsBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->navigateTo(L"reports");
        });
        previewBtns.Children().Append(openDirBtn);
        previewBtns.Children().Append(goReportsBtn);

        previewCard.Children().Append(summaryLbl);
        previewCard.Children().Append(csvPreview);
        previewCard.Children().Append(previewBtns);
        root.Children().Append(MakeCard(previewCard));

        if (auto existingCsv = FindLatestCsvReport(ctx, L"进程报表"))
        {
            size_t totalRows = 0;
            PopulateCsvPreview(*existingCsv, L"最近本地文件：", L"进程实例数", summaryLbl, csvPreview, totalRows);
        }

        exportBtn.Click([ctx, modeCombo, filterBox, feedbackHost, summaryLbl, csvPreview, exportBtn, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            int idx = modeCombo.SelectedIndex();
            std::wstring modeStr = std::to_wstring(idx + 1);
            std::vector<std::wstring> inputs{ modeStr };
            if (idx == 2)
            {
                std::wstring f = core::Trim(filterBox.Text().c_str());
                if (f.empty())
                {
                    SetNetFeedback(feedbackHost, L"筛选进程名不能为空", L"请输入要筛选的进程映像名。", InfoBarSeverity::Error);
                    return;
                }
                inputs.push_back(f);
            }
            inputs.push_back(L"N");

            auto prevCsv = FindLatestCsvReport(ctx, L"进程报表");
            exportBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在导出进程报表", L"正在执行 tasklist 并生成 TXT/CSV 报表...", InfoBarSeverity::Informational);

            ctx->runModule(L"10_export_process.bat", L"10 导出进程状态报表", inputs, true,
                [ctx, weakRoot, exportBtn, feedbackHost, summaryLbl, csvPreview, prevCsv](int code, std::wstring const& fullOutput)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    exportBtn.IsEnabled(true);
                    HandleReportExportFinished(
                        ctx, code, fullOutput, L"进程报表", L"进程实例数", prevCsv, feedbackHost, summaryLbl, csvPreview,
                        L"请检查目标机权限或筛选条件是否匹配到进程。");
                });
        });

        return root;
    }

    // =========================================================================
    // Module 11: 11_firewall_guard.bat
    // =========================================================================
    UIElement BuildModule11View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uEA18",
            L"模块 11 · 防火墙动态封禁与高危端口管控",
            L"对应脚本：modules\\11_firewall_guard.bat (netsh advfirewall firewall)",
            ModeBadgeNet(ctx)));

        if (!s.remoteMode && !ctx->config->IsProcessElevated())
        {
            root.Children().Append(BuildNetNonAdminBanner(ctx, L"11_firewall_guard.bat"));
        }

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        // Row 1: 2-Column Split (Block IP | Block Port)
        Grid twoCol1;
        twoCol1.ColumnSpacing(14);
        ColumnDefinition c0, c1;
        c0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        twoCol1.ColumnDefinitions().Append(c0);
        twoCol1.ColumnDefinitions().Append(c1);

        // Left: Block Suspicious IP (OP 1)
        StackPanel ipCard;
        ipCard.Spacing(10);
        ipCard.Children().Append(MakeSectionTitle(L"封禁指定可疑 IP 地址"));
        ipCard.Children().Append(MakeCaption(L"写入 SecGuard_BlockIP_* 阻断规则，立即拦截恶意扫描或异常外联通信。"));

        TextBox ipBox{ nullptr };
        ipCard.Children().Append(MakeLabeledInput(L"目标 IP 地址或 CIDR 网段", L"例如 192.168.1.100 或 10.0.0.5/24", L"", ipBox));

        ComboBox ipDirCombo;
        ipDirCombo.Header(box_value(L"封禁策略方向"));
        ipDirCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        ipDirCombo.Items().Append(box_value(L"[1] 双向封禁 (入站 + 出站)"));
        ipDirCombo.Items().Append(box_value(L"[2] 仅封禁入站 (IN)"));
        ipDirCombo.Items().Append(box_value(L"[3] 仅封禁出站 (OUT)"));
        ipDirCombo.SelectedIndex(0);
        ipCard.Children().Append(ipDirCombo);

        StackPanel ipBtnRow;
        ipBtnRow.Orientation(Orientation::Horizontal);
        ipBtnRow.Spacing(8);
        Button blockIpBtn = MakeDangerButton(L"\uE72E", L"立即封禁 IP");
        Button extBtn = MakeExtBtnNet(ctx, L"11_firewall_guard.bat", true);
        ipBtnRow.Children().Append(blockIpBtn);
        ipBtnRow.Children().Append(extBtn);
        ipCard.Children().Append(ipBtnRow);

        blockIpBtn.Click([ctx, ipBox, ipDirCombo, feedbackHost, blockIpBtn, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            std::wstring ip = core::Trim(ipBox.Text().c_str());
            if (ip.empty())
            {
                SetNetFeedback(feedbackHost, L"IP 地址不能为空", L"请输入要封禁的可疑 IP 地址或 CIDR 网段。", InfoBarSeverity::Error);
                co_return;
            }
            if (ip == L"0.0.0.0")
            {
                SetNetFeedback(feedbackHost, L"非法封禁目标", L"不允许封禁通配地址 0.0.0.0。", InfoBarSeverity::Error);
                co_return;
            }

            std::vector<std::wstring> inputs{ L"1", ip };
            if (ip == L"127.0.0.1" || ip == L"::1")
            {
                bool ok = co_await ctx->showConfirmDialog(
                    L"确认封禁本地回环地址",
                    L"目标 IP [" + ip + L"] 为本地回环地址，封禁后可能导致本地服务通信异常，是否确认继续？",
                    L"确认封禁",
                    true);
                if (!ok) co_return;
                if (auto alive = weakRoot.get(); !alive) co_return;
                inputs.push_back(L"Y");
            }
            inputs.push_back(std::to_wstring(ipDirCombo.SelectedIndex() + 1));

            blockIpBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在写入防火墙规则", L"正在封禁可疑 IP [" + ip + L"] ...", InfoBarSeverity::Informational);
            ctx->runModule(L"11_firewall_guard.bat", L"11 防火墙封禁 IP: " + ip, inputs, false,
                [weakRoot, blockIpBtn, feedbackHost, ip](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    blockIpBtn.IsEnabled(true);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"IP 封禁已生效", L"已添加针对 [" + ip + L"] 的 SecGuard_BlockIP 防火墙规则。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"封禁失败 (退出码 " + std::to_wstring(code) + L")", L"请检查 IP 格式、管理员权限及 Windows Firewall 服务状态。", InfoBarSeverity::Error);
                    }
                });
        });

        Border ipBorder = MakeCard(ipCard);
        Grid::SetColumn(ipBorder, 0);
        twoCol1.Children().Append(ipBorder);

        // Right: Block High-Risk / Custom Ports (OP 2)
        StackPanel portCard;
        portCard.Spacing(10);
        portCard.Children().Append(MakeSectionTitle(L"高危端口与自定义端口管控"));
        portCard.Children().Append(MakeCaption(L"一键封禁 445/135-139/3389 等勒索与远程高危端口，或自定义端口与协议。"));

        ComboBox portModeCombo;
        portModeCombo.Header(box_value(L"端口封禁方案"));
        portModeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        portModeCombo.Items().Append(box_value(L"[1] 一键封禁勒索与 SMB 高危端口组 (135,137,138,139,445 入站)"));
        portModeCombo.Items().Append(box_value(L"[2] 一键封禁远程桌面高危端口 (3389 TCP+UDP 入站)"));
        portModeCombo.Items().Append(box_value(L"[3] 自定义端口 / 端口范围 (如 445 或 135,139,445)"));
        portModeCombo.SelectedIndex(0);
        portCard.Children().Append(portModeCombo);

        StackPanel customPortWrap;
        customPortWrap.Spacing(8);
        customPortWrap.Visibility(Visibility::Collapsed);

        TextBox customPortBox{ nullptr };
        customPortWrap.Children().Append(MakeLabeledInput(L"自定义端口号或列表", L"例如 445 或 135,139,445 或 8000-8010", L"", customPortBox));

        Grid portOptRow;
        portOptRow.ColumnSpacing(8);
        ColumnDefinition po0, po1;
        po0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        po1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        portOptRow.ColumnDefinitions().Append(po0);
        portOptRow.ColumnDefinitions().Append(po1);

        ComboBox protoCombo;
        protoCombo.Header(box_value(L"传输层协议"));
        protoCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        protoCombo.Items().Append(box_value(L"[1] TCP + UDP"));
        protoCombo.Items().Append(box_value(L"[2] 仅 TCP"));
        protoCombo.Items().Append(box_value(L"[3] 仅 UDP"));
        protoCombo.SelectedIndex(0);
        Grid::SetColumn(protoCombo, 0);
        portOptRow.Children().Append(protoCombo);

        ComboBox pdirCombo;
        pdirCombo.Header(box_value(L"端口方向"));
        pdirCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        pdirCombo.Items().Append(box_value(L"[1] 仅封禁入站 (IN)"));
        pdirCombo.Items().Append(box_value(L"[2] 仅封禁出站 (OUT)"));
        pdirCombo.Items().Append(box_value(L"[3] 双向封禁"));
        pdirCombo.SelectedIndex(0);
        Grid::SetColumn(pdirCombo, 1);
        portOptRow.Children().Append(pdirCombo);

        customPortWrap.Children().Append(portOptRow);
        portCard.Children().Append(customPortWrap);

        portModeCombo.SelectionChanged([portModeCombo, customPortWrap](IInspectable const&, SelectionChangedEventArgs const&)
        {
            customPortWrap.Visibility(portModeCombo.SelectedIndex() == 2 ? Visibility::Visible : Visibility::Collapsed);
        });

        Button blockPortBtn = MakeDangerButton(L"\uEA18", L"执行端口封禁");
        portCard.Children().Append(blockPortBtn);

        blockPortBtn.Click([ctx, portModeCombo, customPortBox, protoCombo, pdirCombo, feedbackHost, blockPortBtn, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            int pmode = portModeCombo.SelectedIndex() + 1;
            std::vector<std::wstring> inputs{ L"2", std::to_wstring(pmode) };
            std::wstring desc;

            if (pmode == 1)
            {
                desc = L"SMB/RPC 高危端口组 (135,137,138,139,445)";
            }
            else if (pmode == 2)
            {
                desc = L"RDP 端口 (3389)";
            }
            else
            {
                std::wstring rawPort = core::Trim(customPortBox.Text().c_str());
                std::wstring compactPort;
                compactPort.reserve(rawPort.size());
                for (wchar_t ch : rawPort)
                {
                    if (ch != L' ') compactPort.push_back(ch);
                }
                if (compactPort.empty())
                {
                    SetNetFeedback(feedbackHost, L"端口号不能为空", L"请输入要封禁的端口号或端口列表。", InfoBarSeverity::Error);
                    co_return;
                }
                int protoMode = protoCombo.SelectedIndex() + 1;
                int pdirMode = pdirCombo.SelectedIndex() + 1;
                inputs.push_back(compactPort);
                inputs.push_back(std::to_wstring(protoMode));
                inputs.push_back(std::to_wstring(pdirMode));
                desc = L"自定义端口 (" + compactPort + L")";

                if (pdirMode == 1 || pdirMode == 3)
                {
                    std::wstring padded = L"," + compactPort + L",";
                    auto curSnap = ctx->config->Settings();
                    bool touchesSsh =
                        padded.find(L",22,") != std::wstring::npos ||
                        padded.find(L",2322,") != std::wstring::npos ||
                        (!curSnap.remotePort.empty() && padded.find(L"," + curSnap.remotePort + L",") != std::wstring::npos);
                    if (touchesSsh)
                    {
                        bool ok = co_await ctx->showConfirmDialog(
                            L"高风险 SSH 端口封禁确认",
                            L"检测到待封禁入站端口包含 SSH 管理端口（22 / 2322 / 当前配置端口），继续执行可能导致远程运维连接立即中断！是否确认？",
                            L"确认封禁",
                            true);
                        if (!ok) co_return;
                        if (auto alive = weakRoot.get(); !alive) co_return;
                        inputs.push_back(L"Y");
                    }
                }
            }

            blockPortBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在配置端口封禁", L"正在写入 " + desc + L" 防火墙阻断规则...", InfoBarSeverity::Informational);
            ctx->runModule(L"11_firewall_guard.bat", L"11 防火墙封禁端口: " + desc, inputs, false,
                [weakRoot, blockPortBtn, feedbackHost, desc](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    blockPortBtn.IsEnabled(true);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"端口封禁成功", L"已生效防火墙端口阻断规则：" + desc + L"。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"端口封禁失败 (退出码 " + std::to_wstring(code) + L")", L"请检查端口格式与管理员权限。", InfoBarSeverity::Error);
                    }
                });
        });

        Border portBorder = MakeCard(portCard);
        Grid::SetColumn(portBorder, 1);
        twoCol1.Children().Append(portBorder);
        root.Children().Append(twoCol1);

        // Row 2: 2-Column Split (Delete Rules | Global Profiles)
        Grid twoCol2;
        twoCol2.ColumnSpacing(14);
        ColumnDefinition d0, d1;
        d0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        d1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        twoCol2.ColumnDefinitions().Append(d0);
        twoCol2.ColumnDefinitions().Append(d1);

        // Left: Delete / Unblock Rules (OP 4)
        StackPanel delCard;
        delCard.Spacing(10);
        delCard.Children().Append(MakeSectionTitle(L"解除封禁与清理防护规则"));

        ComboBox delModeCombo;
        delModeCombo.Header(box_value(L"删除/解除方式"));
        delModeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        delModeCombo.Items().Append(box_value(L"[1] 按 IP 地址解除封禁 (SecGuard_BlockIP_*)"));
        delModeCombo.Items().Append(box_value(L"[2] 按精确规则名称删除规则"));
        delModeCombo.Items().Append(box_value(L"[3] 一键清理全部本工具包规则 (SecGuard_*)"));
        delModeCombo.SelectedIndex(0);
        delCard.Children().Append(delModeCombo);

        TextBox delTargetBox{ nullptr };
        StackPanel delTargetWrap = MakeLabeledInput(L"IP 地址或精确规则名称", L"例如 192.168.1.100 或 SecGuard_BlockPort_3389_TCP_in", L"", delTargetBox);
        delCard.Children().Append(delTargetWrap);

        delModeCombo.SelectionChanged([delModeCombo, delTargetWrap](IInspectable const&, SelectionChangedEventArgs const&)
        {
            delTargetWrap.Visibility(delModeCombo.SelectedIndex() == 2 ? Visibility::Collapsed : Visibility::Visible);
        });

        Button delRuleBtn = MakeStandardButton(L"\uE74D", L"执行解除 / 清理");
        delCard.Children().Append(delRuleBtn);

        delRuleBtn.Click([ctx, delModeCombo, delTargetBox, feedbackHost, delRuleBtn, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            int idx = delModeCombo.SelectedIndex();
            std::vector<std::wstring> inputs{ L"4", std::to_wstring(idx + 1) };
            std::wstring label;

            if (idx == 2)
            {
                bool ok = co_await ctx->showConfirmDialog(
                    L"确认清空全部 SecGuard_* 防护规则",
                    L"此操作将移除当前系统中所有由本工具包创建的 SecGuard_* 防火墙拦截规则，是否继续？",
                    L"确认清空",
                    true);
                if (!ok) co_return;
                if (auto alive = weakRoot.get(); !alive) co_return;
                inputs.push_back(L"Y");
                label = L"清理全部 SecGuard_* 规则";
            }
            else
            {
                std::wstring val = core::Trim(delTargetBox.Text().c_str());
                if (val.empty())
                {
                    SetNetFeedback(feedbackHost, L"输入不能为空", L"请输入要解除封禁的 IP 地址或精确规则名称。", InfoBarSeverity::Error);
                    co_return;
                }
                inputs.push_back(val);
                label = val;
            }

            delRuleBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在执行规则清理", L"正在处理：" + label + L" ...", InfoBarSeverity::Informational);
            ctx->runModule(L"11_firewall_guard.bat", L"11 解除/清理防火墙规则: " + label, inputs, false,
                [weakRoot, delRuleBtn, feedbackHost, label](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    delRuleBtn.IsEnabled(true);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"规则解除/清理完成", L"已完成操作：" + label + L"。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"操作未找到规则或失败 (退出码 " + std::to_wstring(code) + L")", L"请检查目标是否存在或查看下方终端日志。", InfoBarSeverity::Warning);
                    }
                });
        });

        Border delBorder = MakeCard(delCard);
        Grid::SetColumn(delBorder, 0);
        twoCol2.Children().Append(delBorder);

        // Right: Global Firewall Profile Status & Enable (OP 5)
        StackPanel globalCard;
        globalCard.Spacing(10);
        globalCard.Children().Append(MakeSectionTitle(L"Windows 防火墙全局开关管控"));
        globalCard.Children().Append(MakeCaption(L"检测域 (Domain)、专用 (Private) 与公用 (Public) 配置文件防护状态，必要时一键全部启用。"));

        StackPanel fwBtnRow;
        fwBtnRow.Orientation(Orientation::Horizontal);
        fwBtnRow.Spacing(8);
        Button enableFwBtn = MakeAccentButton(L"\uE83D", L"开启全部配置文件防火墙");
        Button checkFwBtn = MakeStandardButton(L"\uE9D2", L"仅检测状态");
        fwBtnRow.Children().Append(enableFwBtn);
        fwBtnRow.Children().Append(checkFwBtn);
        globalCard.Children().Append(fwBtnRow);

        Border globalBorder = MakeCard(globalCard);
        Grid::SetColumn(globalBorder, 1);
        twoCol2.Children().Append(globalBorder);
        root.Children().Append(twoCol2);

        // Row 3: View Firewall Status & Rules Preview Card (OP 3)
        StackPanel viewCard;
        viewCard.Spacing(10);
        viewCard.Children().Append(MakeSectionTitle(L"防火墙状态与规则检索预览"));

        Grid viewToolbar;
        viewToolbar.ColumnSpacing(10);
        ColumnDefinition v0, v1, v2;
        v0.Width(GridLengthHelper::FromValueAndType(300, GridUnitType::Pixel));
        v1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        v2.Width(GridLengthHelper::Auto());
        viewToolbar.ColumnDefinitions().Append(v0);
        viewToolbar.ColumnDefinitions().Append(v1);
        viewToolbar.ColumnDefinitions().Append(v2);

        ComboBox viewModeCombo;
        viewModeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        viewModeCombo.Items().Append(box_value(L"[1] 仅查看本工具包规则 (SecGuard_ 前缀)"));
        viewModeCombo.Items().Append(box_value(L"[2] 按规则名称关键词筛选"));
        viewModeCombo.SelectedIndex(0);
        Grid::SetColumn(viewModeCombo, 0);
        viewToolbar.Children().Append(viewModeCombo);

        TextBox viewKwBox;
        viewKwBox.PlaceholderText(L"输入规则名称关键词（如 3389、BlockIP）...");
        viewKwBox.Visibility(Visibility::Collapsed);
        Grid::SetColumn(viewKwBox, 1);
        viewToolbar.Children().Append(viewKwBox);

        viewModeCombo.SelectionChanged([viewModeCombo, viewKwBox](IInspectable const&, SelectionChangedEventArgs const&)
        {
            viewKwBox.Visibility(viewModeCombo.SelectedIndex() == 1 ? Visibility::Visible : Visibility::Collapsed);
        });

        Button queryRulesBtn = MakeAccentButton(L"\uE8A5", L"查询状态与规则");
        Grid::SetColumn(queryRulesBtn, 2);
        viewToolbar.Children().Append(queryRulesBtn);
        viewCard.Children().Append(viewToolbar);

        TextBox rulesPreviewBox;
        rulesPreviewBox.IsReadOnly(true);
        rulesPreviewBox.AcceptsReturn(true);
        rulesPreviewBox.TextWrapping(TextWrapping::NoWrap);
        rulesPreviewBox.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        rulesPreviewBox.FontSize(12);
        rulesPreviewBox.MinHeight(160);
        rulesPreviewBox.MaxHeight(320);
        rulesPreviewBox.PlaceholderText(L"点击上方按钮读取当前各网络配置文件状态与匹配的防火墙封禁规则...");
        viewCard.Children().Append(rulesPreviewBox);
        root.Children().Append(MakeCard(viewCard));

        queryRulesBtn.Click([ctx, viewModeCombo, viewKwBox, rulesPreviewBox, feedbackHost, queryRulesBtn, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            int idx = viewModeCombo.SelectedIndex();
            std::vector<std::wstring> inputs{ L"3", std::to_wstring(idx + 1) };
            if (idx == 1)
            {
                std::wstring kw = core::Trim(viewKwBox.Text().c_str());
                if (kw.empty())
                {
                    SetNetFeedback(feedbackHost, L"检索关键词不能为空", L"按关键词筛选时请输入规则名称片段。", InfoBarSeverity::Error);
                    return;
                }
                inputs.push_back(kw);
            }

            queryRulesBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在检索防火墙规则", L"正在查询网络配置文件状态与防火墙规则...", InfoBarSeverity::Informational);
            ctx->runModule(L"11_firewall_guard.bat", L"11 查看防火墙状态与规则", inputs, false,
                [weakRoot, queryRulesBtn, rulesPreviewBox, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    queryRulesBtn.IsEnabled(true);
                    rulesPreviewBox.Text(out);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"查询完成", L"防火墙状态与规则列表已更新。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"查询异常 (退出码 " + std::to_wstring(code) + L")", L"请检查管理员权限或防火墙服务状态。", InfoBarSeverity::Warning);
                    }
                });
        });

        checkFwBtn.Click([ctx, rulesPreviewBox, feedbackHost, checkFwBtn, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            checkFwBtn.IsEnabled(false);
            ctx->runModule(L"11_firewall_guard.bat", L"11 检测防火墙开关状态", { L"5", L"N" }, false,
                [weakRoot, checkFwBtn, rulesPreviewBox, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    checkFwBtn.IsEnabled(true);
                    rulesPreviewBox.Text(out);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"防火墙状态检测完成", L"已在下方预览区显示各配置文件当前开关状态。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"状态检测异常 (退出码 " + std::to_wstring(code) + L")", L"请检查 Windows Defender Firewall 服务状态。", InfoBarSeverity::Error);
                    }
                });
        });

        enableFwBtn.Click([ctx, rulesPreviewBox, feedbackHost, enableFwBtn, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            bool ok = co_await ctx->showConfirmDialog(
                L"确认开启全部 Windows 防火墙",
                L"确定要对域、专用、公用全部网络配置文件执行防火墙启用 (allprofiles state on) 吗？",
                L"确认开启",
                false);
            if (!ok) co_return;
            if (auto alive = weakRoot.get(); !alive) co_return;

            enableFwBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在开启防火墙", L"正在开启全部配置文件的 Windows 防火墙...", InfoBarSeverity::Informational);
            ctx->runModule(L"11_firewall_guard.bat", L"11 开启全部配置文件防火墙", { L"5", L"Y" }, false,
                [weakRoot, enableFwBtn, rulesPreviewBox, feedbackHost](int code, std::wstring const& out)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    enableFwBtn.IsEnabled(true);
                    rulesPreviewBox.Text(out);
                    if (code == 0)
                    {
                        SetNetFeedback(feedbackHost, L"防火墙已全部开启", L"域、专用、公用配置文件均已处于防护状态。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        SetNetFeedback(feedbackHost, L"开启防火墙失败 (退出码 " + std::to_wstring(code) + L")", L"修改全局防火墙状态需要管理员权限。", InfoBarSeverity::Error);
                    }
                });
        });

        return root;
    }

    // =========================================================================
    // Module 12: 12_proc_net_audit.bat
    // =========================================================================
    UIElement BuildModule12View(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        root.Children().Append(MakePageHeader(
            L"\uE9F9",
            L"模块 12 · 进程-网络连接 PID 关联审计",
            L"对应脚本：modules\\12_proc_net_audit.bat (netstat -ano 联立 tasklist 按 PID 匹配)",
            ModeBadgeNet(ctx)));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        winrt::weak_ref<StackPanel> weakRoot(root);

        StackPanel cfgCard;
        cfgCard.Spacing(12);
        cfgCard.Children().Append(MakeSectionTitle(L"选择进程-网络连接关联审计模式"));
        cfgCard.Children().Append(MakeCaption(L"联立网络端口连接与实时进程快照，定位外联 IP 与监听端口所属真实进程，导出 TXT 台账与 CSV 报表。"));

        ComboBox modeCombo;
        modeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        modeCombo.Items().Append(box_value(L"[1] 全量关联审计模式 (全部 TCP + UDP 网络连接关联进程)"));
        modeCombo.Items().Append(box_value(L"[2] 外联活动会话审计模式 (仅审计 ESTABLISHED 外联连接)"));
        modeCombo.Items().Append(box_value(L"[3] 监听端口进程审计模式 (仅审计 LISTENING 监听端口及所属进程)"));
        modeCombo.Items().Append(box_value(L"[4] 自定义关键词筛选审计 (支持按进程名 / PID / IP / 端口过滤)"));
        modeCombo.SelectedIndex(0);
        cfgCard.Children().Append(modeCombo);

        TextBox kwBox{ nullptr };
        StackPanel kwWrap = MakeLabeledInput(L"筛选关键词 (进程名 / PID / IP / 端口)", L"例如 chrome.exe、443、192.168 或 1234", L"", kwBox);
        kwWrap.Visibility(Visibility::Collapsed);
        cfgCard.Children().Append(kwWrap);

        modeCombo.SelectionChanged([modeCombo, kwWrap](IInspectable const&, SelectionChangedEventArgs const&)
        {
            kwWrap.Visibility(modeCombo.SelectedIndex() == 3 ? Visibility::Visible : Visibility::Collapsed);
        });

        StackPanel btnRow;
        btnRow.Orientation(Orientation::Horizontal);
        btnRow.Spacing(10);
        Button auditBtn = MakeAccentButton(L"\uE9F9", L"执行关联审计并导出 (TXT + CSV)");
        Button extBtn = MakeExtBtnNet(ctx, L"12_proc_net_audit.bat");
        btnRow.Children().Append(auditBtn);
        btnRow.Children().Append(extBtn);
        cfgCard.Children().Append(btnRow);
        root.Children().Append(MakeCard(cfgCard));

        // Preview & Emergency Linkage Card
        StackPanel previewCard;
        previewCard.Spacing(10);
        previewCard.Children().Append(MakeSectionTitle(L"最新进程-网络连接关联审计报表即时预览"));

        TextBlock summaryLbl = MakeCaption(L"尚未执行关联审计，点击上方按钮抓取并自动同步最新 ProcNetAudit_Report_*.csv。");
        TextBox csvPreview;
        csvPreview.IsReadOnly(true);
        csvPreview.AcceptsReturn(true);
        csvPreview.TextWrapping(TextWrapping::NoWrap);
        csvPreview.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        csvPreview.FontSize(12);
        csvPreview.MinHeight(180);
        csvPreview.MaxHeight(340);

        StackPanel previewBtns;
        previewBtns.Orientation(Orientation::Horizontal);
        previewBtns.Spacing(10);
        Button openDirBtn = MakeStandardButton(L"\uE8B7", L"打开报表目录");
        Button goReportsBtn = MakeStandardButton(L"\uE8A5", L"前往报表浏览器");
        Button goKillBtn = MakeStandardButton(L"\uE9D9", L"模块 01 终止进程");
        Button goFwBtn = MakeStandardButton(L"\uEA18", L"模块 11 防火墙封禁");
        openDirBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            core::BatchRunner::OpenInExplorer(ctx->config->ReportsDir(), false);
        });
        goReportsBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->navigateTo(L"reports");
        });
        goKillBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->navigateTo(L"mod01");
        });
        goFwBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            ctx->navigateTo(L"mod11");
        });
        previewBtns.Children().Append(openDirBtn);
        previewBtns.Children().Append(goReportsBtn);
        previewBtns.Children().Append(goKillBtn);
        previewBtns.Children().Append(goFwBtn);

        previewCard.Children().Append(summaryLbl);
        previewCard.Children().Append(csvPreview);
        previewCard.Children().Append(previewBtns);
        root.Children().Append(MakeCard(previewCard));

        if (auto existingCsv = FindLatestCsvReport(ctx, L"关联审计"))
        {
            size_t totalRows = 0;
            PopulateCsvPreview(*existingCsv, L"最近本地文件：", L"关联连接数", summaryLbl, csvPreview, totalRows);
        }

        auditBtn.Click([ctx, modeCombo, kwBox, feedbackHost, summaryLbl, csvPreview, auditBtn, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            int idx = modeCombo.SelectedIndex();
            std::wstring modeStr = std::to_wstring(idx + 1);
            std::vector<std::wstring> inputs{ modeStr };
            if (idx == 3)
            {
                std::wstring kw = core::Trim(kwBox.Text().c_str());
                if (kw.empty())
                {
                    SetNetFeedback(feedbackHost, L"筛选关键词不能为空", L"自定义筛选模式下请输入进程名、PID、IP 或端口关键词。", InfoBarSeverity::Error);
                    return;
                }
                inputs.push_back(kw);
            }
            inputs.push_back(L"N");

            auto prevCsv = FindLatestCsvReport(ctx, L"关联审计");
            auditBtn.IsEnabled(false);
            SetNetFeedback(feedbackHost, L"正在执行进程-网络关联审计", L"正在联立 netstat -ano 与 tasklist 并生成 TXT/CSV 报表...", InfoBarSeverity::Informational);

            ctx->runModule(L"12_proc_net_audit.bat", L"12 进程-网络连接关联审计", inputs, true,
                [ctx, weakRoot, auditBtn, feedbackHost, summaryLbl, csvPreview, prevCsv](int code, std::wstring const& fullOutput)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    auditBtn.IsEnabled(true);
                    HandleReportExportFinished(
                        ctx, code, fullOutput, L"关联审计", L"关联连接数", prevCsv, feedbackHost, summaryLbl, csvPreview,
                        L"请检查目标机权限、网络/进程状态或筛选条件是否匹配到连接记录。");
                });
        });

        return root;
    }
}
