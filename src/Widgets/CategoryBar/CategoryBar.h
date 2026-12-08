#pragma once
#include "Widgets/MizukiCard/MizukiCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"

// 首页/归档固定在左侧，分类项横向滚动；点击仅切换本地选中外观。
class CategoryBar : public MizukiCard
{
    Q_OBJECT
public:
    explicit CategoryBar(const QList<CategoryItem> &categories, QWidget *parent = nullptr);
};
