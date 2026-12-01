#pragma once

// All dimensions are Qt logical pixels. QWidget geometry is already DPI aware.
namespace ResponsiveLayout
{
    constexpr int Tablet = 768;
    constexpr int Desktop = 1280;
    constexpr int PageWidth = 1440;
    constexpr int SidebarWidth = 280;
    constexpr int Gap = 16;
    constexpr int CardPadding = 12;

    struct Metrics
    {
        bool leftVisible;
        bool rightVisible;
        int margin;
        int titleSize;
        int subtitleSize;
    };

    constexpr Metrics forWidth(int width)
    {
        return width < Tablet
                   ? Metrics{false, false, 12, 45, 18}
                   : width < Desktop
                         ? Metrics{true, false, 16, 64, 24}
                         : Metrics{true, true, 16, 96, 30};
    }
}
