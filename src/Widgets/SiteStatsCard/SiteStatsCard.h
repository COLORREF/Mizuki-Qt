#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SvgIcon/SvgIcon.h"

struct SiteStatsItem
{
    using Icon = SvgIcon::Kind;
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
