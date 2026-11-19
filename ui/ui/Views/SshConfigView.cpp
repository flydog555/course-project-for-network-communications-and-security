#include "pch.h"
#include "Views/SshConfigView.h"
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

    UIElement BuildSshConfigView(std::shared_ptr<AppContext> const& ctx)
    {
        StackPanel root;
        root.Spacing(16);

        auto s = ctx->config->Settings();
        root.Children().Append(MakePageHeader(
            L"\uE713",
            L"SSH 互信与全局连接配置中心",
            L"双向读写 config.bat 配置 · 非对称密钥生成、免密连通探测与公钥部署 (core\\remote_auth.bat)",
            ctx->config->GetSshKeyStatusText()));

        StackPanel feedbackHost;
        feedbackHost.Visibility(Visibility::Collapsed);
        root.Children().Append(feedbackHost);

        auto showMsg = [feedbackHost](std::wstring const& title, std::wstring const& msg, InfoBarSeverity sev)
        {
            feedbackHost.Children().Clear();
            feedbackHost.Children().Append(MakeInfoBar(title, msg, sev));
            feedbackHost.Visibility(Visibility::Visible);
        };

        winrt::weak_ref<StackPanel> weakRoot(root);

        // =====================================================================
        // Card 1: Global Connection Parameters (config.bat)
        // =====================================================================
        StackPanel cfgCard;
        cfgCard.Spacing(12);
        cfgCard.Children().Append(MakeSectionTitle(L"全局连接配置 (与 config.bat 双向同步)"));

        Grid row1;
        row1.ColumnSpacing(12);
        for (int i = 0; i < 3; ++i)
        {
            ColumnDefinition c;
            c.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
            row1.ColumnDefinitions().Append(c);
        }

        TextBox hostBox{ nullptr }, portBox{ nullptr }, userBox{ nullptr };
        auto pHost = MakeLabeledInput(L"目标主机 IP / 域名 (REMOTE_HOST)", L"127.0.0.1", s.remoteHost, hostBox);
        auto pPort = MakeLabeledInput(L"SSH 端口 (REMOTE_PORT)", L"22", s.remotePort, portBox);
        auto pUser = MakeLabeledInput(L"登录用户名 (REMOTE_USER)", L"Administrator", s.remoteUser, userBox);
        Grid::SetColumn(pHost, 0);
        Grid::SetColumn(pPort, 1);
        Grid::SetColumn(pUser, 2);
        row1.Children().Append(pHost);
        row1.Children().Append(pPort);
        row1.Children().Append(pUser);
        cfgCard.Children().Append(row1);

        Grid row2;
        row2.ColumnSpacing(12);
        ColumnDefinition r2c0, r2c1;
        r2c0.Width(GridLengthHelper::FromValueAndType(2, GridUnitType::Star));
        r2c1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        row2.ColumnDefinitions().Append(r2c0);
        row2.ColumnDefinitions().Append(r2c1);

        TextBox keyBox{ nullptr };
        StackPanel keyWrap = MakeLabeledInput(L"本地 SSH 私钥路径 (SSH_KEY_PATH)", L"例如 C:\\Users\\...\\.ssh\\id_ed25519", s.sshKeyPath, keyBox);
        Grid::SetColumn(keyWrap, 0);
        row2.Children().Append(keyWrap);

        TextBox tempDirBox{ nullptr };
        StackPanel tempWrap = MakeLabeledInput(L"远程临时目录 (REMOTE_TEMP_DIR)", L"C:\\Windows\\Temp", s.remoteTempDir, tempDirBox);
        Grid::SetColumn(tempWrap, 1);
        row2.Children().Append(tempWrap);
        cfgCard.Children().Append(row2);

        ComboBox defaultModeCombo;
        defaultModeCombo.Header(box_value(L"默认执行模式 (DEFAULT_EXEC_MODE)"));
        defaultModeCombo.HorizontalAlignment(HorizontalAlignment::Stretch);
        defaultModeCombo.Items().Append(box_value(L"[1] 远程 SSH 推送执行模式 (Ansible Agentless 姿势 B)"));
        defaultModeCombo.Items().Append(box_value(L"[0] 本机直接执行模式 (Local-First)"));
        defaultModeCombo.SelectedIndex(s.remoteMode ? 0 : 1);
        cfgCard.Children().Append(defaultModeCombo);

        auto applyUiToConfig = [ctx, hostBox, portBox, userBox, keyBox, tempDirBox, defaultModeCombo]()
        {
            auto next = ctx->config->Settings();
            std::wstring h = core::Trim(hostBox.Text().c_str());
            std::wstring p = core::Trim(portBox.Text().c_str());
            std::wstring u = core::Trim(userBox.Text().c_str());
            std::wstring k = core::Trim(keyBox.Text().c_str());
            std::wstring td = core::Trim(tempDirBox.Text().c_str());
            next.remoteHost = h.empty() ? L"127.0.0.1" : h;
            next.remotePort = p.empty() ? L"22" : p;
            next.remoteUser = u.empty() ? L"Administrator" : u;
            next.sshKeyPath = ctx->config->ExpandWinVars(k);
            next.remoteTempDir = td.empty() ? L"C:\\Windows\\Temp" : td;
            next.remoteMode = (defaultModeCombo.SelectedIndex() == 0);
            ctx->config->UpdateSettings(next);
            ctx->refreshHeaderStatus();
        };

        StackPanel cfgBtns;
        cfgBtns.Orientation(Orientation::Horizontal);
        cfgBtns.Spacing(10);
        Button saveCfgBtn = MakeAccentButton(L"\uE74E", L"保存配置到 config.bat");
        Button autoKeyBtn = MakeStandardButton(L"\uE8D7", L"自动检测本地密钥");
        Button reloadCfgBtn = MakeStandardButton(L"\uE72C", L"从 config.bat 重新加载");

        saveCfgBtn.Click([ctx, applyUiToConfig, showMsg](IInspectable const&, RoutedEventArgs const&)
        {
            applyUiToConfig();
            if (ctx->config->SaveToConfigBat())
            {
                showMsg(L"配置已保存", L"已将连接参数以 ANSI/GBK 兼容格式写入 config.bat，GUI 与 main.bat 均已同步。", InfoBarSeverity::Success);
            }
            else
            {
                showMsg(L"保存失败", L"未能写入 config.bat，请确认下方脚本根目录有效且具备写权限。", InfoBarSeverity::Error);
            }
        });

        autoKeyBtn.Click([ctx, keyBox, showMsg](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring detected = ctx->config->DetectDefaultSshKeyPath();
            keyBox.Text(detected);
            std::error_code ec;
            if (!detected.empty() && std::filesystem::exists(detected, ec))
            {
                showMsg(L"已检测到底层密钥", L"已定位私钥文件：" + detected, InfoBarSeverity::Success);
            }
            else
            {
                showMsg(L"未找到现有密钥", L"已设为默认路径 " + detected + L"，可点击下方「生成本地 Ed25519 密钥对」一键创建。", InfoBarSeverity::Warning);
            }
        });

        reloadCfgBtn.Click([ctx, hostBox, portBox, userBox, keyBox, tempDirBox, defaultModeCombo, showMsg](IInspectable const&, RoutedEventArgs const&)
        {
            if (ctx->config->LoadFromConfigBat())
            {
                auto reloaded = ctx->config->Settings();
                hostBox.Text(reloaded.remoteHost);
                portBox.Text(reloaded.remotePort);
                userBox.Text(reloaded.remoteUser);
                keyBox.Text(reloaded.sshKeyPath);
                tempDirBox.Text(reloaded.remoteTempDir);
                defaultModeCombo.SelectedIndex(reloaded.remoteMode ? 0 : 1);
                ctx->refreshHeaderStatus();
                showMsg(L"已重新加载", L"已从 config.bat 读取最新配置。", InfoBarSeverity::Success);
            }
            else
            {
                showMsg(L"加载失败", L"未找到或无法读取 config.bat。", InfoBarSeverity::Error);
            }
        });

        cfgBtns.Children().Append(saveCfgBtn);
        cfgBtns.Children().Append(autoKeyBtn);
        cfgBtns.Children().Append(reloadCfgBtn);
        cfgCard.Children().Append(cfgBtns);
        root.Children().Append(MakeCard(cfgCard));

        // =====================================================================
        // Card 2: SSH Asymmetric Key & Trust Center
        // =====================================================================
        StackPanel sshCard;
        sshCard.Spacing(12);
        sshCard.Children().Append(MakeSectionTitle(L"SSH 非对称密钥互信中心"));

        TextBlock keyStatusLbl = MakeCaption(L"当前密钥状态：" + ctx->config->GetSshKeyStatusText());
        sshCard.Children().Append(keyStatusLbl);

        TextBox pubPreviewBox;
        pubPreviewBox.IsReadOnly(true);
        pubPreviewBox.AcceptsReturn(true);
        pubPreviewBox.TextWrapping(TextWrapping::Wrap);
        pubPreviewBox.FontFamily(FontFamily(L"Cascadia Mono, Consolas"));
        pubPreviewBox.FontSize(12);
        pubPreviewBox.MinHeight(72);
        pubPreviewBox.MaxHeight(120);
        pubPreviewBox.PlaceholderText(L"尚未检测到 .pub 公钥内容，可点击「生成本地 Ed25519 密钥对」创建...");
        sshCard.Children().Append(pubPreviewBox);

        auto refreshPubPreview = [ctx, keyStatusLbl, pubPreviewBox]()
        {
            keyStatusLbl.Text(L"当前密钥状态：" + ctx->config->GetSshKeyStatusText());
            std::wstring pub = ctx->config->ReadPublicKeyContent();
            pubPreviewBox.Text(pub);
        };
        refreshPubPreview();

        StackPanel sshActionRow;
        sshActionRow.Orientation(Orientation::Horizontal);
        sshActionRow.Spacing(10);

        Button probeBtn = MakeAccentButton(L"\uE701", L"探测 SSH 互信免密连通性");
        Button genKeyBtn = MakeStandardButton(L"\uE8D7", L"生成本地 Ed25519 密钥对");
        Button deployBtn = MakeStandardButton(L"\uE898", L"部署公钥到目标主机 (终端交互)");
        Button copyPubBtn = MakeStandardButton(L"\uE8C8", L"复制公钥");

        probeBtn.Click([ctx, applyUiToConfig, probeBtn, showMsg, weakRoot](IInspectable const&, RoutedEventArgs const&)
        {
            applyUiToConfig();
            auto cur = ctx->config->Settings();
            std::wstring keyOpt;
            std::error_code ec;
            if (!cur.sshKeyPath.empty() && std::filesystem::exists(cur.sshKeyPath, ec))
            {
                keyOpt = L"-i \"" + cur.sshKeyPath + L"\" ";
            }
            std::wstring cmd =
                L"ssh " + keyOpt +
                L"-p " + cur.remotePort +
                L" -o BatchMode=yes -o ConnectTimeout=5 -o StrictHostKeyChecking=accept-new " +
                cur.remoteUser + L"@" + cur.remoteHost + L" \"echo [SSH_AUTH_SUCCESS]\"";

            probeBtn.IsEnabled(false);
            showMsg(L"正在进行安全握手探测", L"正在向 " + cur.remoteUser + L"@" + cur.remoteHost + L":" + cur.remotePort + L" 发起免密测试...", InfoBarSeverity::Informational);

            ctx->runRawCommand(L"探测 SSH 免密互信", cmd, cur.rootDir.wstring(), "",
                [weakRoot, probeBtn, showMsg, cur](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    probeBtn.IsEnabled(true);
                    if (code == 0)
                    {
                        showMsg(L"SSH 密钥互信验证通过",
                            L"成功免密连接到 " + cur.remoteUser + L"@" + cur.remoteHost + L":" + cur.remotePort + L"，姿势 B 远程运维已就绪。",
                            InfoBarSeverity::Success);
                    }
                    else
                    {
                        showMsg(L"SSH 免密探测失败 (退出码 " + std::to_wstring(code) + L")",
                            L"可能原因：目标主机 OpenSSH Server 未启动、端口不可达，或公钥尚未写入目标机 administrators_authorized_keys / authorized_keys。",
                            InfoBarSeverity::Error);
                    }
                });
        });

        genKeyBtn.Click([ctx, keyBox, applyUiToConfig, refreshPubPreview, showMsg, weakRoot](IInspectable const&, RoutedEventArgs const&) -> winrt::fire_and_forget
        {
            std::wstring sshDir = ctx->config->ExpandWinVars(L"%USERPROFILE%\\.ssh");
            std::wstring targetKey = sshDir + L"\\id_ed25519";
            std::error_code ec;
            bool exists = std::filesystem::exists(targetKey, ec);
            if (exists)
            {
                bool ok = co_await ctx->showConfirmDialog(
                    L"密钥已存在，是否覆盖生成？",
                    L"检测到本地已存在私钥 [" + targetKey + L"]。重新生成将覆盖现有密钥对，且需重新部署公钥至所有受控主机。",
                    L"确认覆盖生成",
                    true);
                if (!ok) co_return;
            }
            if (auto alive = weakRoot.get(); !alive) co_return;

            std::filesystem::create_directories(sshDir, ec);
            std::wstring cmd =
                L"cmd.exe /c echo y| ssh-keygen -t ed25519 -f \"" + targetKey + L"\" -N \"\" -C \"BatchAdmin_WinUI\"";

            showMsg(L"正在生成密钥对", L"正在生成高安全性 Ed25519 非对称密钥对...", InfoBarSeverity::Informational);
            ctx->runRawCommand(L"生成 Ed25519 SSH 密钥对", cmd, sshDir, "",
                [ctx, weakRoot, keyBox, targetKey, applyUiToConfig, refreshPubPreview, showMsg](int code, std::wstring const&)
                {
                    if (auto alive = weakRoot.get(); !alive) return;
                    if (code == 0)
                    {
                        keyBox.Text(targetKey);
                        applyUiToConfig();
                        refreshPubPreview();
                        showMsg(L"Ed25519 密钥对生成成功", L"已更新私钥路径并载入最新公钥预览，请点击「部署公钥到目标主机」完成首次互信。", InfoBarSeverity::Success);
                    }
                    else
                    {
                        showMsg(L"密钥生成失败 (退出码 " + std::to_wstring(code) + L")", L"请确认本机已安装 Windows OpenSSH Client (ssh-keygen)。", InfoBarSeverity::Error);
                    }
                });
        });

        deployBtn.Click([ctx, applyUiToConfig, showMsg](IInspectable const&, RoutedEventArgs const&)
        {
            applyUiToConfig();
            ctx->config->SaveToConfigBat();
            auto cur = ctx->config->Settings();
            std::filesystem::path authBat = ctx->config->CorePath(L"remote_auth.bat");
            std::error_code ec;
            if (!std::filesystem::exists(authBat, ec))
            {
                showMsg(L"未找到认证脚本", L"未找到 core\\remote_auth.bat，请确认脚本根目录设置正确。", InfoBarSeverity::Error);
                return;
            }
            core::BatchRunner::LaunchExternalConsole(
                L"/k call \"" + authBat.wstring() + L"\" deploy",
                cur.rootDir.wstring(),
                false);
            showMsg(L"已打开部署终端", L"请在弹出的控制台窗口中确认部署并输入一次目标主机密码，以自动完成公钥注入与 ACL 加固。", InfoBarSeverity::Informational);
        });

        copyPubBtn.Click([pubPreviewBox, showMsg](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring pub = core::Trim(pubPreviewBox.Text().c_str());
            if (pub.empty())
            {
                showMsg(L"暂无公钥可复制", L"请先生成 SSH 密钥对或指定有效私钥路径。", InfoBarSeverity::Warning);
                return;
            }
            winrt::Windows::ApplicationModel::DataTransfer::DataPackage pkg;
            pkg.SetText(pub);
            winrt::Windows::ApplicationModel::DataTransfer::Clipboard::SetContent(pkg);
            showMsg(L"已复制到剪贴板", L"公钥内容已复制到系统剪贴板。", InfoBarSeverity::Success);
        });

        sshActionRow.Children().Append(probeBtn);
        sshActionRow.Children().Append(genKeyBtn);
        sshActionRow.Children().Append(deployBtn);
        sshActionRow.Children().Append(copyPubBtn);
        sshCard.Children().Append(sshActionRow);
        root.Children().Append(MakeCard(sshCard));

        // =====================================================================
        // Card 3: Toolkit Root Path Diagnostics
        // =====================================================================
        StackPanel diagCard;
        diagCard.Spacing(10);
        diagCard.Children().Append(MakeSectionTitle(L"批处理脚本根目录定位与环境诊断"));

        TextBox rootInputBox{ nullptr };
        diagCard.Children().Append(MakeLabeledInput(L"脚本根目录路径 (包含 config.bat、main.bat 与 modules\\)", L"例如 C:\\...\\代码", s.rootDir.wstring(), rootInputBox));

        TextBlock diagSummary = MakeCaption(L"");
        auto updateDiagSummary = [ctx, diagSummary]()
        {
            std::error_code ec;
            auto cur = ctx->config->Settings();
            bool hasCfg = !cur.rootDir.empty() && std::filesystem::exists(ctx->config->ConfigBatPath(), ec);
            bool hasMain = !cur.rootDir.empty() && std::filesystem::exists(ctx->config->MainBatPath(), ec);
            bool hasAuth = !cur.rootDir.empty() && std::filesystem::exists(ctx->config->CorePath(L"remote_auth.bat"), ec);
            bool hasExec = !cur.rootDir.empty() && std::filesystem::exists(ctx->config->CorePath(L"remote_exec.bat"), ec);
            int mods = ctx->config->CountAvailableModules();

            diagSummary.Text(
                std::wstring(L"config.bat: ") + (hasCfg ? L"已找到" : L"缺失") +
                L"  |  main.bat: " + (hasMain ? L"已找到" : L"缺失") +
                L"  |  remote_auth.bat: " + (hasAuth ? L"已找到" : L"缺失") +
                L"  |  remote_exec.bat: " + (hasExec ? L"已找到" : L"缺失") +
                L"  |  业务模块: " + std::to_wstring(mods) + L" / 10");
        };
        updateDiagSummary();
        diagCard.Children().Append(diagSummary);

        Button applyRootBtn = MakeStandardButton(L"\uE8B7", L"应用路径并重新加载");
        applyRootBtn.Click([ctx, rootInputBox, hostBox, portBox, userBox, keyBox, tempDirBox, defaultModeCombo, updateDiagSummary, showMsg](IInspectable const&, RoutedEventArgs const&)
        {
            std::wstring raw = core::Trim(rootInputBox.Text().c_str());
            if (raw.empty() || !ctx->config->SetRootDir(std::filesystem::path(raw)))
            {
                showMsg(L"无效的脚本根目录", L"指定目录中未同时检测到 config.bat/main.bat 与 modules\\ 文件夹。", InfoBarSeverity::Error);
                return;
            }
            auto reloaded = ctx->config->Settings();
            hostBox.Text(reloaded.remoteHost);
            portBox.Text(reloaded.remotePort);
            userBox.Text(reloaded.remoteUser);
            keyBox.Text(reloaded.sshKeyPath);
            tempDirBox.Text(reloaded.remoteTempDir);
            defaultModeCombo.SelectedIndex(reloaded.remoteMode ? 0 : 1);
            ctx->refreshHeaderStatus();
            updateDiagSummary();
            showMsg(L"根目录已切换", L"已加载新目录下的 config.bat 与功能模块。", InfoBarSeverity::Success);
        });
        diagCard.Children().Append(applyRootBtn);
        root.Children().Append(MakeCard(diagCard));

        return root;
    }
}
