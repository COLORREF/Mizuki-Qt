#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/DrawnIcon/DrawnIcon.h"

struct SiteStatsItem
{
    using Icon = DrawnIcon::Kind;
    QString label;
    QString value;
    Icon icon;
};

// 只展示调用方传入的统计值，不计算或请求站点数据。
class SiteStatsCard : public SidebarCard
{
public:
    explicit SiteStatsCard(const QList<SiteStatsItem> &items, QWidget *parent = nullptr);
};
