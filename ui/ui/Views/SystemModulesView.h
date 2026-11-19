#pragma once

#include "Views/AppContext.h"

#include <memory>

namespace ui::views
{
    winrt::Microsoft::UI::Xaml::UIElement BuildModule01View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule02View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule03View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule04View(std::shared_ptr<AppContext> const& ctx);
    winrt::Microsoft::UI::Xaml::UIElement BuildModule05View(std::shared_ptr<AppContext> const& ctx);
}
