#include "pch.h"
#include "Views/UiFactory.h"

namespace ui::views::factory
{
    using namespace winrt;
    using namespace winrt::Windows::Foundation;
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    using namespace winrt::Microsoft::UI::Xaml::Media;

    namespace
    {
        StackPanel MakeButtonContent(wchar_t const* glyph, std::wstring const& text)
        {
            StackPanel sp;
            sp.Orientation(Orientation::Horizontal);
            sp.Spacing(8);

            if (glyph != nullptr && glyph[0] != L'\0')
            {
                FontIcon icon;
                icon.Glyph(glyph);
                icon.FontSize(14);
                icon.VerticalAlignment(VerticalAlignment::Center);
                sp.Children().Append(icon);
            }

            TextBlock tb;
            tb.Text(text);
            tb.VerticalAlignment(VerticalAlignment::Center);
            sp.Children().Append(tb);
            return sp;
        }
    }

    Style TryGetAppStyle(wchar_t const* key)
    {
        if (key == nullptr)
        {
            return nullptr;
        }
        auto resources = Application::Current().Resources();
        auto boxed = box_value(key);
        if (resources.HasKey(boxed))
        {
            return resources.Lookup(boxed).try_as<Style>();
        }
        return nullptr;
    }

    FontIcon MakeIcon(wchar_t const* glyph, double fontSize, bool useAccent)
    {
        FontIcon icon;
        if (useAccent)
        {
            if (auto style = TryGetAppStyle(L"AccentIconStyle"))
            {
                icon.Style(style);
            }
        }
        icon.Glyph(glyph);
        icon.FontSize(fontSize);
        return icon;
    }

    Border MakeCard(UIElement const& child, double padding)
    {
        Border border;
        if (auto style = TryGetAppStyle(L"CardBorderStyle"))
        {
            border.Style(style);
        }
        border.Padding(ThicknessHelper::FromUniformLength(padding));
        border.Child(child);
        return border;
    }

    Border MakeSubCard(UIElement const& child, double padding)
    {
        Border border;
        if (auto style = TryGetAppStyle(L"SubCardBorderStyle"))
        {
            border.Style(style);
        }
        border.Padding(ThicknessHelper::FromUniformLength(padding));
        border.Child(child);
        return border;
    }

    TextBlock MakeSectionTitle(std::wstring const& text)
    {
        TextBlock tb;
        if (auto style = TryGetAppStyle(L"SectionTitleStyle"))
        {
            tb.Style(style);
        }
        else
        {
            tb.FontSize(16);
            tb.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
        }
        tb.Text(text);
        return tb;
    }

    TextBlock MakeCaption(std::wstring const& text)
    {
        TextBlock tb;
        if (auto style = TryGetAppStyle(L"MutedCaptionStyle"))
        {
            tb.Style(style);
        }
        else
        {
            tb.FontSize(12);
        }
        tb.Text(text);
        tb.TextWrapping(TextWrapping::Wrap);
        return tb;
    }

    Grid MakePageHeader(
        wchar_t const* glyph,
        std::wstring const& title,
        std::wstring const& subtitle,
        std::wstring const& badgeText,
        bool isWarningBadge)
    {
        Grid grid;
        ColumnDefinition col0;
        col0.Width(GridLengthHelper::Auto());
        ColumnDefinition col1;
        col1.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        ColumnDefinition col2;
        col2.Width(GridLengthHelper::Auto());
        grid.ColumnDefinitions().Append(col0);
        grid.ColumnDefinitions().Append(col1);
        grid.ColumnDefinitions().Append(col2);
        grid.Margin(ThicknessHelper::FromLengths(0, 0, 0, 8));

        Border iconBox;
        if (auto style = TryGetAppStyle(L"IconBoxBorderStyle"))
        {
            iconBox.Style(style);
        }
        iconBox.Width(44);
        iconBox.Height(44);
        iconBox.CornerRadius(CornerRadiusHelper::FromUniformRadius(8));
        iconBox.VerticalAlignment(VerticalAlignment::Center);
        iconBox.Margin(ThicknessHelper::FromLengths(0, 0, 14, 0));

        FontIcon icon = MakeIcon(glyph, 20, true);
        icon.HorizontalAlignment(HorizontalAlignment::Center);
        icon.VerticalAlignment(VerticalAlignment::Center);
        iconBox.Child(icon);
        Grid::SetColumn(iconBox, 0);
        grid.Children().Append(iconBox);

        StackPanel titleStack;
        titleStack.VerticalAlignment(VerticalAlignment::Center);
        titleStack.Spacing(2);

        TextBlock titleBlock;
        if (auto style = TryGetAppStyle(L"PageTitleStyle"))
        {
            titleBlock.Style(style);
        }
        else
        {
            titleBlock.FontSize(24);
            titleBlock.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
        }
        titleBlock.Text(title);
        titleStack.Children().Append(titleBlock);

        if (!subtitle.empty())
        {
            TextBlock sub = MakeCaption(subtitle);
            sub.FontSize(13);
            titleStack.Children().Append(sub);
        }
        Grid::SetColumn(titleStack, 1);
        grid.Children().Append(titleStack);

        if (!badgeText.empty())
        {
            Border badge;
            badge.CornerRadius(CornerRadiusHelper::FromUniformRadius(14));
            badge.Padding(ThicknessHelper::FromLengths(12, 6, 12, 6));
            badge.VerticalAlignment(VerticalAlignment::Center);
            badge.BorderThickness(ThicknessHelper::FromUniformLength(1));

            if (isWarningBadge)
            {
                badge.Background(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(32, 232, 152, 26)));
                badge.BorderBrush(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(140, 232, 152, 26)));
            }
            else
            {
                badge.Background(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(28, 16, 137, 62)));
                badge.BorderBrush(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(130, 16, 137, 62)));
            }

            TextBlock badgeTb;
            if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
            {
                badgeTb.Style(style);
            }
            badgeTb.Text(badgeText);
            badgeTb.FontSize(12);
            badgeTb.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
            badge.Child(badgeTb);
            Grid::SetColumn(badge, 2);
            grid.Children().Append(badge);
        }

        return grid;
    }

    StackPanel MakeLabeledInput(
        std::wstring const& label,
        std::wstring const& placeholder,
        std::wstring const& defaultValue,
        TextBox& outTextBox)
    {
        StackPanel panel;
        panel.Spacing(6);

        TextBlock lbl;
        if (auto style = TryGetAppStyle(L"PrimaryTextStyle"))
        {
            lbl.Style(style);
        }
        lbl.Text(label);
        lbl.FontSize(13);
        lbl.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
        panel.Children().Append(lbl);

        TextBox tb;
        tb.PlaceholderText(placeholder);
        tb.Text(defaultValue);
        tb.HorizontalAlignment(HorizontalAlignment::Stretch);
        panel.Children().Append(tb);

        outTextBox = tb;
        return panel;
    }

    Button MakeAccentButton(wchar_t const* glyph, std::wstring const& text)
    {
        Button btn;
        if (auto style = TryGetAppStyle(L"AccentButtonStyle"))
        {
            btn.Style(style);
        }
        btn.Content(MakeButtonContent(glyph, text));
        return btn;
    }

    Button MakeStandardButton(wchar_t const* glyph, std::wstring const& text)
    {
        Button btn;
        btn.Content(MakeButtonContent(glyph, text));
        return btn;
    }

    Button MakeDangerButton(wchar_t const* glyph, std::wstring const& text)
    {
        Button btn;
        auto baseBg = SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 196, 43, 28));
        auto hoverBg = SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 178, 36, 22));
        auto pressBg = SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 152, 28, 17));
        auto whiteFg = SolidColorBrush(winrt::Microsoft::UI::Colors::White());

        btn.Background(baseBg);
        btn.Foreground(whiteFg);
        btn.BorderBrush(SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 165, 32, 20)));
        btn.Resources().Insert(box_value(L"ButtonBackgroundPointerOver"), hoverBg);
        btn.Resources().Insert(box_value(L"ButtonBackgroundPressed"), pressBg);
        btn.Resources().Insert(box_value(L"ButtonForegroundPointerOver"), whiteFg);
        btn.Resources().Insert(box_value(L"ButtonForegroundPressed"), whiteFg);
        btn.Content(MakeButtonContent(glyph, text));
        return btn;
    }

    InfoBar MakeInfoBar(
        std::wstring const& title,
        std::wstring const& message,
        InfoBarSeverity severity)
    {
        InfoBar bar;
        bar.Title(title);
        bar.Message(message);
        bar.Severity(severity);
        bar.IsOpen(true);
        bar.IsClosable(false);
        return bar;
    }

    winrt::Windows::Foundation::IAsyncOperation<bool> ShowConfirmDialogAsync(
        XamlRoot xamlRoot,
        ElementTheme theme,
        std::wstring title,
        std::wstring message,
        std::wstring confirmText,
        bool isDanger)
    {
        static bool s_dialogOpen = false;
        if (xamlRoot == nullptr || s_dialogOpen)
        {
            co_return false;
        }
        s_dialogOpen = true;

        ContentDialog dialog;
        dialog.XamlRoot(xamlRoot);
        dialog.RequestedTheme(theme);
        dialog.Title(box_value(title));

        TextBlock body;
        body.Text(message);
        body.TextWrapping(TextWrapping::Wrap);
        body.MaxWidth(440);
        dialog.Content(body);

        dialog.PrimaryButtonText(confirmText);
        dialog.CloseButtonText(L"取消");
        dialog.DefaultButton(isDanger ? ContentDialogButton::Close : ContentDialogButton::Primary);

        if (isDanger)
        {
            Style primaryBtnStyle;
            primaryBtnStyle.TargetType(winrt::xaml_typename<Button>());
            primaryBtnStyle.Setters().Append(Setter(
                Control::BackgroundProperty(),
                SolidColorBrush(winrt::Microsoft::UI::ColorHelper::FromArgb(255, 196, 43, 28))));
            primaryBtnStyle.Setters().Append(Setter(
                Control::ForegroundProperty(),
                SolidColorBrush(winrt::Microsoft::UI::Colors::White())));
            dialog.PrimaryButtonStyle(primaryBtnStyle);
        }

        bool confirmed = false;
        try
        {
            auto result = co_await dialog.ShowAsync();
            confirmed = (result == ContentDialogResult::Primary);
        }
        catch (...)
        {
            confirmed = false;
        }

        s_dialogOpen = false;
        co_return confirmed;
    }
}
