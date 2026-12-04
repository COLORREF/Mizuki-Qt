#pragma once
#include "Widgets/MizukiCard/MizukiCard.h"
#include <QStringList>
#include <QList>

class QVBoxLayout;

// WidgetLayout 对应的侧栏容器：标题、强调线和内容间距。
class SidebarCard : public MizukiCard
{
public:
    explicit SidebarCard(const QString &title, QWidget *parent = nullptr);
protected:
    void paintEvent(QPaintEvent *event) override;
    QVBoxLayout *contentLayout;
private:
    QString _title;
};

struct CategoryItem
{
    QString name;
    int count;
};

class CategoriesCard : public SidebarCard
{
public:
    explicit CategoriesCard(const QList<CategoryItem> &items, QWidget *parent = nullptr);
};

class TagsCard : public SidebarCard
{
public:
    explicit TagsCard(const QStringList &tags, QWidget *parent = nullptr);
};
