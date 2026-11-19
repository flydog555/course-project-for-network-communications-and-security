#pragma once

#include "Views/AppContext.h"

#include <memory>

namespace ui::views
{
    winrt::Microsoft::UI::Xaml::UIElement BuildDashboardView(std::shared_ptr<AppContext> const& ctx);
}
