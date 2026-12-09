#pragma once
#include <QtGlobal>
// Shared visual tokens; independent of viewport breakpoints.
namespace UiMetrics
{
constexpr int PageWidth = 1536;
constexpr int SidebarWidth = 280;
constexpr int Gap = 16;
constexpr int CardPadding = 12;
constexpr int CardRadius = 16;
namespace Banner
{
constexpr int TitleWeight = 700;
constexpr int SubtitleWeight = 400;
constexpr qreal TitleLineHeight = 1.1;
constexpr qreal SubtitleLineHeightRem = 2;
constexpr qreal TextGapRem = 0.75;
constexpr qreal PaddingHorizontalRem = 1.5;
constexpr int PaddingTopRem = 4;
constexpr int PaddingBottomRem = 2;
constexpr int ShadowOffsetY = 2;
constexpr int ShadowBlur = 12;
} // namespace Banner
} // namespace UiMetrics
