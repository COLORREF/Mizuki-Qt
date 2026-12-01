//
// Created by TX on 2026/6/23.
//

#include "AvatarButton.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>

#include "Core/SizeManager/SizeManager.h"

constexpr qreal kCornerRadius = 12.0; // 圆角半径，对齐 Mizuki rounded-xl

AvatarButton::AvatarButton(QWidget *parent) :
    QPushButton(parent)
{
    setFlat(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(SizeManager::manager(), &SizeManager::sizeAdjustmentCompleted, this, &AvatarButton::recalcSizeAndPixmap);
}

void AvatarButton::setAvatarPixmap(const QPixmap &pixmap)
{
    _sourcePixmap = pixmap;
    recalcSizeAndPixmap();
}

void AvatarButton::recalcSizeAndPixmap()
{
    const int wh = qMax(1, width());
    setFixedHeight(wh);

    if (!_sourcePixmap.isNull())
        _scaledPixmap = _sourcePixmap.scaled(
            QSize(wh, wh),
            Qt::AspectRatioMode::KeepAspectRatioByExpanding,
            Qt::TransformationMode::SmoothTransformation
        );

    update();
}

void AvatarButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // 圆角裁剪路径
    QPainterPath clipPath;
    clipPath.addRoundedRect(rect(), kCornerRadius, kCornerRadius);
    painter.setClipPath(clipPath);

    if (_scaledPixmap.isNull())
        return;

    // 等比放大填充后居中绘制，超出部分由 clipPath 裁剪为圆角
    const int x = (width() - _scaledPixmap.width()) / 2;
    const int y = (height() - _scaledPixmap.height()) / 2;
    painter.drawPixmap(x, y, _scaledPixmap);
}

void AvatarButton::resizeEvent(QResizeEvent *event)
{
    QPushButton::resizeEvent(event);
    recalcSizeAndPixmap();
}
