#pragma once

#include "Views/AppContext.h"

#include <memory>

namespace ui::views
{
    winrt::Microsoft::UI::Xaml::UIElement BuildModule06View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule07View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule08View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule09View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule10View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule11View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule12View(std::shared_ptr<AppContext> const& ctx);
}
