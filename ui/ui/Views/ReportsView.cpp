#include "pch.h"
#include "Views/ReportsView.h"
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
        std::wstring FormatBytes(uintmax_t bytes)
        {
            if (bytes >= 1024 * 1024)
            {
                wchar_t buf[32]{};
                ::swprintf_s(buf, L"%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
                return buf;
            }
            if (bytes >= 1024)
            {
                wchar_t buf[32]{};
                ::swprintf_s(buf, L"%.1f KB", static_cast<double>(bytes) / 1024.0);
                return buf;
            }
            return std::to_wstring(bytes) + L" B";
        }

        std::wstring RenderReportContent(core::ReportEntry const& entry, std::wstring const& filterKw, size_t& outLineCount)
        {
            std::wstring raw = core::ReadTextFileAuto(entry.fullPath);
            if (raw.empty())
            {
                outLineCount = 0;
                return L"(文件为空或无法读取)";
            }

            std::wstring kw = core::ToLower(core::Trim(filterKw));
            auto lines = core::SplitLines(raw);

            if (entry.extension == L"CSV")
            {
                std::vector<std::vector<std::wstring>> rows;
                size_t colCount = 0;
                for (size_t i = 0; i < lines.size(); ++i)
                {
                    if (i > 0 && !kw.empty() && core::ToLower(lines[i]).find(kw) == std::wstring::npos)
                    {
                        continue;
                    }
                    auto parsed = core::ParseCsvLine(lines[i]);
                    colCount = std::max(colCount, parsed.size());
                    rows.push_back(std::move(parsed));
                }

                outLineCount = rows.size() > 0 ? (rows.size() - 1) : 0;
                if (colCount == 0)
                {
                    return raw;
                }

                std::vector<size_t> widths(colCount, 6);
                size_t const measureLimit = std::min<size_t>(rows.size(), 300);
                for (size_t r = 0; r < measureLimit; ++r)
                {
                    for (size_t c = 0; c < rows[r].size(); ++c)
                    {
                        widths[c] = std::min<size_t>(40, std::max(widths[c], rows[r][c].size() + 2));
                    }
                }

                std::wostringstream oss;
                size_t const maxDisplay = std::min<size_t>(rows.size(), 600);
                for (size_t r = 0; r < maxDisplay; ++r)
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
                        oss << std::wstring(std::min<size_t>(totalW, 130), L'-') << L"\r\n";
                    }
                }
                if (rows.size() > maxDisplay)
                {
                    oss << L"\r\n... 为保障流畅渲染仅展示前 " << maxDisplay << L" 行，完整内容请使用「用默认程序打开」。";
                }
                return oss.str();
            }

            // TXT mode
            std::wostringstream oss;
            size_t matched = 0;
            for (auto const& l : lines)
            {
                if (!kw.empty() && core::ToLower(l).find(kw) == std::wstring::npos)
                {
                    continue;
                }
                oss << l << L"\r\n";
                ++matched;
                if (matched >= 800)
                {
                    oss << L"\r\n... 已截断超出 800 行部分，完整文件请用默认程序打开。";
                    break;
                }
            }
            outLineCount = matched;
            return oss.str();
        }
    }

    UIElement BuildReportsView(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(14);

        root.Children().Append(MakePageHeader(
            L"\uE8A5",
            L"审计报表浏览器",
            L"自动扫描 output\\reports\\ 中的 TXT 与 CSV 网络/进程/关联审计报表（支持 GBK 与 UTF-8 自动解码）",
            ctx->config->ReportsDir().filename().wstring()));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        // Top Filter Toolbar Card
        Grid toolbar;
        toolbar.ColumnSpacing(10);
        ColumnDefinition t0, t1, t2, t3, t4;
        t0.Width(GridLengthHelper::FromValueAndType(140, GridUnitType::Pixel));
        t1.Width(GridLengthHelper::FromValueAndType(120, GridUnitType::Pixel));
        t2.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        t3.Width(GridLengthHelper::Auto());
        t4.Width(GridLengthHelper::Auto());
        toolbar.ColumnDefinitions().Append(t0);
        toolbar.ColumnDefinitions().Append(t1);
        toolbar.ColumnDefinitions().Append(t2);
        toolbar.ColumnDefinitions().Append(t3);
        toolbar.ColumnDefinitions().Append(t4);

        ComboBox catCombo;
        catCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        catCombo.Items().Append(box_value(L"全部分类"));
        catCombo.Items().Append(box_value(L"网络报表"));
        catCombo.Items().Append(box_value(L"进程报表"));
        catCombo.Items().Append(box_value(L"关联审计"));
        catCombo.SelectedIndex(0);
        Grid::SetColumn(catCombo, 0);
        toolbar.Children().Append(catCombo);

        ComboBox extCombo;
        extCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        extCombo.Items().Append(box_value(L"全部格式"));
        extCombo.Items().Append(box_value(L"CSV"));
        extCombo.Items().Append(box_value(L"TXT"));
        extCombo.SelectedIndex(0);
        Grid::SetColumn(extCombo, 1);
        toolbar.Children().Append(extCombo);

        TextBox searchBox;
        searchBox.PlaceholderText(L"搜索文件名或报表内容关键词（如 svchost、LISTENING、443）...");
        Grid::SetColumn(searchBox, 2);
        toolbar.Children().Append(searchBox);

        Button refreshBtn = MakeAccentButton(L"\uE72C", L"刷新列表");
        Grid::SetColumn(refreshBtn, 3);
        toolbar.Children().Append(refreshBtn);

        Button openDirBtn = MakeStandardButton(L"\uE8B7", L"打开目录");
        Grid::SetColumn(openDirBtn, 4);
        toolbar.Children().Append(openDirBtn);
        root.Children().Append(MakeCard(toolbar, 14.0));

        // 2-Column Split Layout
        Grid splitGrid;
        splitGrid.ColumnSpacing(14);
        ColumnDefinition sc0, sc1;
        sc0.Width(GridLengthHelper::FromValueAndType(320, GridUnitType::Pixel));
        sc1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        splitGrid.ColumnDefinitions().Append(sc0);
        splitGrid.ColumnDefinitions().Append(sc1);

        // Left: File List Card
        StackPanel leftPanel;
        leftPanel.Spacing(8);
        TextBlock listHeader = MakeSectionTitle(L"报表文件列表");
        TextBlock listCount = MakeCaption(L"共 0 份报表");
        ListView fileList;
        fileList.Height(480);
        fileList.SelectionMode(ListViewSelectionMode::Single);
        leftPanel.Children().Append(listHeader);
        leftPanel.Children().Append(listCount);
        leftPanel.Children().Append(fileList);
        Border leftCard = MakeCard(leftPanel, 14.0);
        Grid::SetColumn(leftCard, 0);
        splitGrid.Children().Append(leftCard);

        // Right: Preview Card
        StackPanel rightPanel;
        rightPanel.Spacing(10);

        Grid rightHeader;
        ColumnDefinition rh0, rh1;
        rh0.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        rh1.Width(GridLengthHelper::Auto());
        rightHeader.ColumnDefinitions().Append(rh0);
        rightHeader.ColumnDefinitions().Append(rh1);

        StackPanel metaStack;
        metaStack.Spacing(2);
        TextBlock selTitle = MakeSectionTitle(L"未选择报表");
        TextBlock selMeta = MakeCaption(L"请在左侧列表选择一份 TXT 或 CSV 报表文件进行预览");
        metaStack.Children().Append(selTitle);
        metaStack.Children().Append(selMeta);
        Grid::SetColumn(metaStack, 0);
        rightHeader.Children().Append(metaStack);

        StackPanel fileActions;
        fileActions.Orientation(Orientation::Horizontal);
        fileActions.Spacing(8);
        Button locateBtn = MakeStandardButton(L"\uE8B7", L"定位文件");
        Button openExtBtn = MakeStandardButton(L"\uE8A7", L"外部打开");
        Button delBtn = MakeDangerButton(L"\uE74D", L"删除");
        locateBtn.IsEnabled(false);
        openExtBtn.IsEnabled(false);
        delBtn.IsEnabled(false);
        fileActions.Children().Append(locateBtn);
        fileActions.Children().Append(openExtBtn);
        fileActions.Children().Append(delBtn);
        Grid::SetColumn(fileActions, 1);
        rightHeader.Children().Append(fileActions);
        rightPanel.Children().Append(rightHeader);

        TextBox contentBox;
        contentBox.IsReadOnly(true);
        contentBox.AcceptsReturn(true);
        contentBox.TextWrapping(TextWrapping::NoWrap);
        contentBox.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        contentBox.FontSize(12);
        contentBox.Height(450);
        contentBox.PlaceholderText(L"报表内容将在这里结构化展示...");
        rightPanel.Children().Append(contentBox);

        Border rightCard = MakeCard(rightPanel, 14.0);
        Grid::SetColumn(rightCard, 1);
        splitGrid.Children().Append(rightCard);
        root.Children().Append(splitGrid);

        auto allReports = std::make_shared<std::vector<core::ReportEntry>>();
        auto filteredReports = std::make_shared<std::vector<core::ReportEntry>>();
        auto selectedIndex = std::make_shared<int>(-1);

        auto renderSelected = [filteredReports, selectedIndex, searchBox, selTitle, selMeta, contentBox, locateBtn, openExtBtn, delBtn]()
        {
            int idx = *selectedIndex;
            if (idx < 0 || static_cast<size_t>(idx) >= filteredReports->size())
            {
                selTitle.Text(L"未选择报表");
                selMeta.Text(L"请在左侧列表选择一份 TXT 或 CSV 报表文件进行预览");
                contentBox.Text(L"");
                locateBtn.IsEnabled(false);
                openExtBtn.IsEnabled(false);
                delBtn.IsEnabled(false);
                return;
            }

            auto const& entry = (*filteredReports)[static_cast<size_t>(idx)];
            size_t lineCount = 0;
            std::wstring rendered = RenderReportContent(entry, searchBox.Text().c_str(), lineCount);
            selTitle.Text(entry.filename);
            selMeta.Text(entry.fullPath.wstring() + L"  |  大小: " + FormatBytes(entry.sizeBytes) +
                         L"  |  匹配记录/行数: " + std::to_wstring(lineCount));
            contentBox.Text(rendered);
            locateBtn.IsEnabled(true);
            openExtBtn.IsEnabled(true);
            delBtn.IsEnabled(true);
        };

        auto applyFilter = [allReports, filteredReports, catCombo, extCombo, searchBox, fileList, listCount, selectedIndex, renderSelected]()
        {
            filteredReports->clear();
            fileList.Items().Clear();

            int catIdx = catCombo.SelectedIndex();
            int extIdx = extCombo.SelectedIndex();
            std::wstring kw = core::ToLower(core::Trim(searchBox.Text().c_str()));

            for (auto const& r : *allReports)
            {
                if (catIdx == 1 && r.category != L"网络报表") continue;
                if (catIdx == 2 && r.category != L"进程报表") continue;
                if (catIdx == 3 && r.category != L"关联审计") continue;
                if (extIdx == 1 && r.extension != L"CSV") continue;
                if (extIdx == 2 && r.extension != L"TXT") continue;

                // Filter by filename if list matches, or keep all if keyword is meant for content search
                if (!kw.empty() && core::ToLower(r.filename).find(kw) == std::wstring::npos)
                {
                    // Check file content lightly if filename doesn't match
                    std::wstring previewText = core::ToLower(core::ReadTextFileAuto(r.fullPath));
                    if (previewText.find(kw) == std::wstring::npos)
                    {
                        continue;
                    }
                }

                filteredReports->push_back(r);

                StackPanel itemCard;
                itemCard.Spacing(3);
                itemCard.Padding(ThicknessHelper::FromLengths(2, 4, 2, 4));

                TextBlock nameTb;
                if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
                {
                    nameTb.Style(style);
                }
                nameTb.Text(r.filename);
                nameTb.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
                nameTb.FontSize(13);
                nameTb.TextTrimming(TextTrimming::CharacterEllipsis);
                itemCard.Children().Append(nameTb);

                TextBlock subTb = MakeCaption(r.category + L" · " + r.extension + L" · " + FormatBytes(r.sizeBytes));
                itemCard.Children().Append(subTb);

                TextBlock timeTb = MakeCaption(r.modifiedTimeStr);
                itemCard.Children().Append(timeTb);

                fileList.Items().Append(itemCard);
            }

            listCount.Text(L"匹配 " + std::to_wstring(filteredReports->size()) + L" / 总计 " + std::to_wstring(allReports->size()) + L" 份报表");
            if (!filteredReports->empty())
            {
                *selectedIndex = 0;
                fileList.SelectedIndex(0);
            }
            else
            {
                *selectedIndex = -1;
                renderSelected();
            }
        };

        auto reloadAll = [ctx, allReports, applyFilter]()
        {
            *allReports = ctx->config->ScanReports();
            applyFilter();
        };

        fileList.SelectionChanged([fileList, selectedIndex, renderSelected](IInspectable const&, SelectionChangedEventArgs const&)
        {
            *selectedIndex = fileList.SelectedIndex();
            renderSelected();
        });

        catCombo.SelectionChanged([applyFilter](IInspectable const&, SelectionChangedEventArgs const&) { applyFilter(); });
        extCombo.SelectionChanged([applyFilter](IInspectable const&, SelectionChangedEventArgs const&) { applyFilter(); });
        searchBox.TextChanged([applyFilter](IInspectable const&, TextChangedEventArgs const&) { applyFilter(); });
        refreshBtn.Click([reloadAll](IInspectable const&, RoutedEventArgs const&) { reloadAll(); });

        openDirBtn.Click([ctx](IInspectable const&, RoutedEventArgs const&)
        {
            std::error_code ec;
            auto dir = ctx->config->ReportsDir();
            std::filesystem::create_directories(dir, ec);
            core::BatchRunner::OpenInExplorer(dir, false);
        });

        locateBtn.Click([filteredReports, selectedIndex](IInspectable const&, RoutedEventArgs const&)
        {
            int idx = *selectedIndex;
            if (idx >= 0 && static_cast<size_t>(idx) < filteredReports->size())
            {
                core::BatchRunner::OpenInExplorer((*filteredReports)[static_cast<size_t>(idx)].fullPath, true);
            }
        });

        openExtBtn.Click([filteredReports, selectedIndex](IInspectable const&, RoutedEventArgs const&)
        {
            int idx = *selectedIndex;
            if (idx >= 0 && static_cast<size_t>(idx) < filteredReports->size())
            {
                core::BatchRunner::OpenWithShell((*filteredReports)[static_cast<size_t>(idx)].fullPath);
            }
        });

        winrt::weak_ref<StackPanel> weakRoot(root);
        delBtn.Click([ctx, filteredReports, selectedIndex, reloadAll, feedbackHost, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            int idx = *selectedIndex;
            if (idx < 0 || static_cast<size_t>(idx) >= filteredReports->size())
            {
                co_return;
            }
            auto entry = (*filteredReports)[static_cast<size_t>(idx)];
            bool ok = co_await ctx->showConfirmDialog(
                L"确认删除报表文件",
                L"确定要永久删除报表 [" + entry.filename + L"] 吗？",
                L"确认删除",
                true);
            if (!ok) co_return;
            if (auto alive = weakRoot.get(); !alive) co_return;

            std::error_code ec;
            if (std::filesystem::remove(entry.fullPath, ec))
            {
                feedbackHost.Children().Clear();
                feedbackHost.Children().Append(MakeInfoBar(L"已删除报表", L"已删除文件：" + entry.filename, InfoBarSeverity::Success));
                feedbackHost.Visibility(Visibility::Visible);
                reloadAll();
            }
            else
            {
                feedbackHost.Children().Clear();
                feedbackHost.Children().Append(MakeInfoBar(L"删除失败", L"无法删除文件（可能被其他程序占用）。", InfoBarSeverity::Error));
                feedbackHost.Visibility(Visibility::Visible);
            }
        });

        reloadAll();
        return root;
    }
}
