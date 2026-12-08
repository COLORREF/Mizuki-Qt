#pragma once
#include "Widgets/MizukiCard/MizukiCard.h"
#include <QStringList>
#include <QList>

class QVBoxLayout;

// TODO（下一阶段）：完善卡片的抽象封装。
// - SidebarCard 统一标题、指示线、内容区和可选底部区的布局与样式接口。
// - 提取带计数列表供分类和系列复用，标签列表及索引按钮作为独立内容组件。
// - 增加 SidebarCardBuilder，提供分类、系列、标签等具体卡片的创建函数。
// - 允许派生 builder 添加创建函数、覆盖外壳或内容创建的虚函数。
// - 卡片接管内容 QWidget 的所有权；主题和尺寸继续沿用 Palette、UiMetrics。
// - 页面迁移为通过 builder 创建卡片，并验证迁移前后的视觉及断点布局一致。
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
protected:
    CategoriesCard(const QString &title, const QList<CategoryItem> &items, const QString &footerText, QWidget *parent);
};

class TagsCard : public SidebarCard
{
public:
    explicit TagsCard(const QStringList &tags, QWidget *parent = nullptr);
};
