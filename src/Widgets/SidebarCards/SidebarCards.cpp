#include "SidebarCards.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/UiMetrics.h"
#include <QAbstractButton>
#include <QPainter>
#include <QVBoxLayout>
#include <QResizeEvent>

namespace {
// 对齐 CategoryList 的文本按钮与 TagList 的 tonal chip。
class SidebarButton : public QAbstractButton
{
public:
    SidebarButton(const QString &label, int count, QWidget *parent)
        : QAbstractButton(parent), _count(count)
    {
        setText(label);
        setAccessibleName(label);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        QFont textFont;
        textFont.setFamilies({"Outfit", "Yozai Medium"});
        textFont.setPixelSize(14);
        textFont.setWeight(QFont::Medium);
        setFont(textFont);
        setFixedHeight(count < 0 ? 32 : 40);
        connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    }
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text()) + 24, height()}; }
protected:
    void enterEvent(QEnterEvent *event) override { QAbstractButton::enterEvent(event); update(); }
    void leaveEvent(QEvent *event) override { QAbstractButton::leaveEvent(event); update(); }
    void paintEvent(QPaintEvent *) override
    {
        auto &colors = Palette::instance();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const bool chip = _count < 0;
        const int radius = chip ? 16 : 12;
        if (chip) {
            const auto role = isDown() ? ColorRole::BtnRegularBgActive
                : underMouse() ? ColorRole::BtnRegularBgHover : ColorRole::BtnRegularBg;
            painter.setBrush(colors[role]);
            painter.drawRoundedRect(rect(), radius, radius);
        }
        if (underMouse() || isDown() || hasFocus()) {
            QColor overlay = colors[chip ? ColorRole::OnSurfaceVariant : ColorRole::Primary];
            overlay.setAlphaF(isDown() || hasFocus() ? 0.12 : 0.08);
            painter.setBrush(overlay);
            painter.drawRoundedRect(rect(), radius, radius);
        }
        QRect textRect = rect().adjusted(chip ? 12 : 8, 0, -8, 0);
        if (!chip) {
            QFont badgeFont = font();
            badgeFont.setPixelSize(12);
            badgeFont.setBold(true);
            painter.setFont(badgeFont);
            const QString number = QString::number(_count);
            const int badgeWidth = qMax(32, QFontMetrics(badgeFont).horizontalAdvance(number) + 16);
            QRect badge(width() - 8 - badgeWidth, 6, badgeWidth, 28);
            painter.setBrush(colors[ColorRole::SecondaryContainer]);
            painter.drawRoundedRect(badge, 8, 8);
            painter.setPen(colors[ColorRole::OnSecondaryContainer]);
            painter.drawText(badge, Qt::AlignCenter, number);
            textRect.setRight(badge.left() - 16);
        }
        painter.setFont(font());
        painter.setPen(colors[chip ? ColorRole::BtnContent : ColorRole::OnSurface]);
        painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                         fontMetrics().elidedText(text(), Qt::ElideRight, textRect.width()));
        if (hasFocus()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(colors[ColorRole::Primary], 2));
            painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), radius, radius);
        }
    }
private:
    int _count; // -1 表示无计数徽标的标签。
};

class TagWrap : public QWidget
{
public:
    TagWrap(const QStringList &tags, QWidget *parent) : QWidget(parent)
    {
        for (const auto &tag : tags)
            _buttons.append(new SidebarButton(tag, -1, this));
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }
    int heightForWidth(int width) const override { return arrange(width, false); }
    QSize sizeHint() const override { return {248, heightForWidth(248)}; }
protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        const int contentHeight = arrange(event->size().width(), true);
        setMinimumHeight(contentHeight);
        updateGeometry();
    }
private:
    int arrange(int width, bool apply) const
    {
        int x = 0;
        int y = 0;
        for (auto *button : _buttons) {
            const int itemWidth = qMin(width, button->sizeHint().width());
            if (x > 0 && x + itemWidth > width) { x = 0; y += 40; }
            if (apply) button->setGeometry(x, y, itemWidth, 32);
            x += itemWidth + 8;
        }
        return _buttons.isEmpty() ? 0 : y + 32;
    }
    QList<SidebarButton *> _buttons;
};
}

SidebarCard::SidebarCard(const QString &title, QWidget *parent)
    : MizukiCard(parent), contentLayout(new QVBoxLayout(this)), _title(title)
{
    setBorderVisible(false);
    setCornerRadius(UiMetrics::CardRadius);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    contentLayout->setContentsMargins(16, 48, 16, 16);
    contentLayout->setSpacing(2);
}

void SidebarCard::paintEvent(QPaintEvent *event)
{
    MizukiCard::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Palette::instance()[ColorRole::Primary]);
    painter.drawRoundedRect(QRectF(16, 20, 4, 16), 2, 2);
    QFont titleFont;
    titleFont.setFamilies({"Outfit", "Yozai Medium"});
    titleFont.setPixelSize(16);
    titleFont.setWeight(QFont::DemiBold);
    painter.setFont(titleFont);
    painter.setPen(Palette::instance()[ColorRole::OnSurface]);
    painter.drawText(QRect(28, 16, width() - 44, 24), Qt::AlignVCenter, _title);
}

CategoriesCard::CategoriesCard(const QList<CategoryItem> &items, QWidget *parent)
    : SidebarCard(QStringLiteral("分类"), parent)
{
    for (const auto &item : items)
        contentLayout->addWidget(new SidebarButton(item.name, item.count, this));
}

TagsCard::TagsCard(const QStringList &tags, QWidget *parent)
    : SidebarCard(QStringLiteral("标签"), parent)
{
    contentLayout->addWidget(new TagWrap(tags, this));
}
