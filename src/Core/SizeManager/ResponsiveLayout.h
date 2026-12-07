#pragma once
#include <QSize>
#include <QtMath>

// All dimensions are Qt logical pixels. QWidget geometry is already DPI aware.
namespace ResponsiveLayout
{
    constexpr int Tablet = 1024; // Shirone lg: primary sidebar becomes a column
    constexpr int Desktop = 1280;

    struct Metrics
    {
        bool leftVisible;
        bool rightVisible;
        int margin;
        int titleSize;
        int subtitleSize;
        int gap = 16;
        int cardRadius = 16;
        int bannerHeight = 240;
        int waveHeight = 0;
        bool stacked = false;
        bool compactPostCards = false; // Shirone 的视口 md 断点。
    };

    constexpr Metrics forWidth(int width)
    {
        Metrics result{true, width >= Desktop, width < 768 ? 7 : 16,
                       width < 768 ? 39 : width < Tablet ? 44 : 80,
                       width < 768 ? 16 : width < Tablet ? 18 : 24,
                       16, 16}; // Shirone spacing/radius tokens are fixed CSS pixels.
        result.stacked = width < Tablet;
        result.compactPostCards = width < 768;
        return result;
    }
}

// Pure calculation: no widget access, all values in Qt logical pixels.
inline ResponsiveLayout::Metrics layoutForViewport(QSize viewport)
{
    auto result = ResponsiveLayout::forWidth(viewport.width());
    // Shirone Layout.astro and BannerStage.astro; no legacy page scaling.
    const int width = viewport.width();
    result.bannerHeight = width < 480 ? qMax(392, qRound(viewport.height() * 0.70))
        : width < 768 ? qMax(438, qRound(viewport.height() * 0.75))
        : width < 1024 ? qMax(500, qRound(viewport.height() * 0.70))
        : qRound(viewport.height() * 0.65);
    result.waveHeight = viewport.width() >= 768
        ? qRound(qBound(72.0, viewport.height() * 0.15, 152.0))
        : qRound(qBound(40.0, viewport.height() * 0.08, 72.0));
    return result;
}
