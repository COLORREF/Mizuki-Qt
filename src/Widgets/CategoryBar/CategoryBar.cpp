#include "CategoryBar.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QAbstractButton>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QFocusEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>

namespace {
class CategoryPill : public QAbstractButton
{
public:
    CategoryPill(const QString &label, int count, bool home, QWidget *parent)
        : QAbstractButton(parent), _count(count), _home(home)
    {
        setText(label);
        setAccessibleName(label);
        setFont(UiFont::make(14, QFont::Medium));
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setCheckable(true);
        setFixedHeight(32);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    }
    QSize sizeHint() const override
    {
        if (_home) return {42, 32};
        const int badgeWidth = _count < 0 ? 0 : QFontMetrics(UiFont::make(11, QFont::DemiBold), this).horizontalAdvance(QString::number(_count)) + 12;
        return {fontMetrics().horizontalAdvance(text()) + 24 + (_count < 0 ? 0 : badgeWidth + 8), 32};
    }
protected:
    void focusInEvent(QFocusEvent *event) override
    {
        _showFocus = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason
            || event->reason() == Qt::ShortcutFocusReason;
        QAbstractButton::focusInEvent(event);
        update();
    }
    void focusOutEvent(QFocusEvent *event) override
    {
        _showFocus = false;
        QAbstractButton::focusOutEvent(event);
        update();
    }
    void changeEvent(QEvent *event) override
    {
        QAbstractButton::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange)
            updateGeometry();
    }
    void enterEvent(QEnterEvent *event) override { QAbstractButton::enterEvent(event); update(); }
    void leaveEvent(QEvent *event) override { QAbstractButton::leaveEvent(event); update(); }
    void paintEvent(QPaintEvent *) override
    {
        auto &colors = Palette::instance();
        const QColor foreground = colors[isChecked() ? ColorRole::OnPrimary : ColorRole::BtnContent];
        ColorRole background = isDown() ? ColorRole::BtnRegularBgActive
            : underMouse() ? ColorRole::BtnRegularBgHover : ColorRole::BtnRegularBg;
        if (isChecked()) background = ColorRole::Primary;
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[background]);
        painter.drawRoundedRect(rect(), 16, 16);
        if (underMouse() || isDown() || _showFocus) {
            QColor overlay = foreground;
            overlay.setAlphaF(isDown() || _showFocus ? 0.12 : 0.08);
            painter.setBrush(overlay);
            painter.drawRoundedRect(rect(), 16, 16);
        }
        if (_home) {
            SvgIcon::paint(painter, SvgIcon::Kind::Home, QRectF(12, 7, 18, 18), foreground);
        } else {
            painter.setFont(font());
            painter.setPen(foreground);
            painter.drawText(rect().adjusted(12, 0, -12, 0), Qt::AlignVCenter, text());
            if (_count >= 0) {
                const QString number = QString::number(_count);
                painter.setFont(UiFont::make(11, QFont::DemiBold));
                const int badgeWidth = painter.fontMetrics().horizontalAdvance(number) + 12;
                const QRectF badge(width() - 12 - badgeWidth, 7, badgeWidth, 18);
                painter.setPen(Qt::NoPen);
                painter.setBrush(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::BtnRegularBgActive]);
                painter.drawRoundedRect(badge, 6, 6);
                painter.setPen(colors[isChecked() ? ColorRole::Primary : ColorRole::BtnContent]);
                painter.drawText(badge, Qt::AlignCenter, number);
            }
        }
        if (_showFocus) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(colors[ColorRole::Primary], 2));
            painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 16, 16);
        }
    }
private:
    bool _showFocus = false;
    int _count;
    bool _home;
};

class CategoryScroller : public QScrollArea
{
public:
    explicit CategoryScroller(QWidget *parent) : QScrollArea(parent)
    {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidgetResizable(true);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(32);
        setAutoFillBackground(false);
        viewport()->setAutoFillBackground(false);
    }
protected:
    void wheelEvent(QWheelEvent *event) override
    {
        auto *bar = horizontalScrollBar();
        const int delta = event->pixelDelta().isNull()
            ? (event->angleDelta().x() ? event->angleDelta().x() : event->angleDelta().y()) / 3
            : (event->pixelDelta().x() ? event->pixelDelta().x() : event->pixelDelta().y());
        const int previous = bar->value();
        bar->setValue(previous - delta);
        if (bar->value() != previous) event->accept();
        else event->ignore();
    }
};
}

CategoryBar::CategoryBar(const QList<CategoryItem> &categories, QWidget *parent)
    : MizukiCard(parent)
{
    setBorderVisible(false);
    setFixedHeight(48);
    setMinimumWidth(0);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(8, 8, 8, 8);
    row->setSpacing(8);
    auto *group = new QButtonGroup(this);
    auto *home = new CategoryPill(QStringLiteral("首页"), -1, true, this);
    auto *archive = new CategoryPill(QStringLiteral("归档"), -1, false, this);
    group->addButton(home);
    group->addButton(archive);
    home->setChecked(true);
    row->addWidget(home);
    row->addWidget(archive);
    auto *scroller = new CategoryScroller(this);
    auto *list = new QWidget(scroller);
    auto *items = new QHBoxLayout(list);
    items->setContentsMargins(0, 0, 0, 0);
    items->setSpacing(8);
    items->setSizeConstraint(QLayout::SetMinimumSize);
    for (const auto &category : categories) {
        auto *pill = new CategoryPill(category.name, category.count, false, list);
        group->addButton(pill);
        items->addWidget(pill);
    }
    items->addStretch();
    scroller->setWidget(list);
    list->setAutoFillBackground(false);
    row->addWidget(scroller, 1);
}
