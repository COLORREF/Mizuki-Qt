#include "CardButton.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include <QPainter>

CardButton::CardButton(SvgIcon::Kind icon, const QString &label, Style style, int size, QWidget *parent)
    : QAbstractButton(parent), _icon(icon), _style(style)
{
    setAccessibleName(label);
    setToolTip(label);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setFont(UiFont::make(12, QFont::Medium));
    if (style == Style::TonalText) {
        setText(label);
        setFixedSize(fontMetrics().horizontalAdvance(label) + 44, 32);
    } else setFixedSize(size, size);
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void CardButton::setIconKind(SvgIcon::Kind icon) { _icon = icon; update(); }
void CardButton::enterEvent(QEnterEvent *event) { QAbstractButton::enterEvent(event); update(); }
void CardButton::leaveEvent(QEvent *event) { QAbstractButton::leaveEvent(event); update(); }

void CardButton::paintEvent(QPaintEvent *)
{
    auto &colors = Palette::instance();
    QColor foreground = colors[ColorRole::OnSurfaceVariant];
    QColor background = Qt::transparent;
    qreal radius = width() / 2.0;
    if (_style == Style::Filled) {
        background = colors[ColorRole::Primary];
        foreground = colors[ColorRole::OnPrimary];
    } else if (_style == Style::TonalText) {
        background = colors[ColorRole::SecondaryContainer];
        foreground = colors[ColorRole::OnSecondaryContainer];
        radius = 12;
    } else if (_style == Style::Close) {
        background = colors[ColorRole::BtnRegularBg];
        if (underMouse()) {
            background = colors[ColorRole::ErrorContainer];
            foreground = colors[ColorRole::Error];
        }
    } else if (underMouse() || isChecked()) foreground = colors[ColorRole::Primary];
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    painter.drawRoundedRect(rect(), radius, radius);
    if (underMouse() || isDown() || isChecked()) {
        QColor overlay = foreground;
        overlay.setAlphaF(isDown() ? 0.12 : 0.08);
        painter.setBrush(overlay);
        painter.drawRoundedRect(rect(), radius, radius);
    }
    const int iconSize = _style == Style::TonalText || width() <= 20 ? 16 : width() <= 32 ? 20 : 24;
    QRectF iconRect((width() - iconSize) / 2.0, (height() - iconSize) / 2.0, iconSize, iconSize);
    if (_style == Style::TonalText) {
        painter.setFont(font());
        painter.setPen(foreground);
        painter.drawText(rect().adjusted(12, 0, -32, 0), Qt::AlignVCenter, text());
        iconRect.moveLeft(width() - 28);
    }
    SvgIcon::paint(painter, _icon, iconRect, foreground);
    if (hasFocus()) {
        painter.setPen(QPen(colors[ColorRole::Primary], 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), radius, radius);
    }
}
