#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QDate>
#include <QSet>

// 文章日期由调用方传入，切月只改变本地展示。
class CalendarCard : public SidebarCard
{
public:
    explicit CalendarCard(const QSet<QDate> &postDates, QWidget *parent = nullptr);
};
