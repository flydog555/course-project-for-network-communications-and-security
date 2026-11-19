#pragma once

#include <string>

namespace ui::views::factory
{
    winrt::Microsoft::UI::Xaml::Style TryGetAppStyle(wchar_t const* key);

    winrt::Microsoft::UI::Xaml::Controls::FontIcon MakeIcon(
        wchar_t const* glyph,
        double fontSize = 16.0,
        bool useAccent = false);

    winrt::Microsoft::UI::Xaml::Controls::Border MakeCard(
        winrt::Microsoft::UI::Xaml::UIElement const& child,
        double padding = 20.0);

    winrt::Microsoft::UI::Xaml::Controls::Border MakeSubCard(
        winrt::Microsoft::UI::Xaml::UIElement const& child,
        double padding = 14.0);

    winrt::Microsoft::UI::Xaml::Controls::TextBlock MakeSectionTitle(
        std::wstring const& text);

    winrt::Microsoft::UI::Xaml::Controls::TextBlock MakeCaption(
        std::wstring const& text);

    winrt::Microsoft::UI::Xaml::Controls::Grid MakePageHeader(
        wchar_t const* glyph,
        std::wstring const& title,
        std::wstring const& subtitle,
        std::wstring const& badgeText = {},
        bool isWarningBadge = false);

    winrt::Microsoft::UI::Xaml::Controls::StackPanel MakeLabeledInput(
        std::wstring const& label,
        std::wstring const& placeholder,
        std::wstring const& defaultValue,
        winrt::Microsoft::UI::Xaml::Controls::TextBox& outTextBox);

    winrt::Microsoft::UI::Xaml::Controls::Button MakeAccentButton(
        wchar_t const* glyph,
        std::wstring const& text);

    winrt::Microsoft::UI::Xaml::Controls::Button MakeStandardButton(
        wchar_t const* glyph,
        std::wstring const& text);

    winrt::Microsoft::UI::Xaml::Controls::Button MakeDangerButton(
        wchar_t const* glyph,
        std::wstring const& text);

    winrt::Microsoft::UI::Xaml::Controls::InfoBar MakeInfoBar(
        std::wstring const& title,
        std::wstring const& message,
        winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);

    winrt::Windows::Foundation::IAsyncOperation<bool> ShowConfirmDialogAsync(
        winrt::Microsoft::UI::Xaml::XamlRoot xamlRoot,
        winrt::Microsoft::UI::Xaml::ElementTheme theme,
        std::wstring title,
        std::wstring message,
        std::wstring confirmText,
        bool isDanger);
}
