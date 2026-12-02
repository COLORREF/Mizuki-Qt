//
// Created by TX on 2026/6/23.
//

#include "AvatarButton.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QImage>
#include <QtMath>


constexpr qreal kCornerRadius = 12.0; // 圆角半径，对齐 Shirone shape-corner-m

AvatarButton::AvatarButton(QWidget *parent) :
    QPushButton(parent)
{
    setFlat(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void AvatarButton::setAvatarPixmap(const QPixmap &pixmap)
{
    _sourcePixmap = pixmap;
    _scaledPixmap = QPixmap();
    recalcSizeAndPixmap();
}

void AvatarButton::recalcSizeAndPixmap()
{
    const int wh = qMax(1, width());
    setFixedHeight(wh);

    update();
}

void AvatarButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    // 圆角裁剪路径
    QPainterPath clipPath;
    clipPath.addRoundedRect(rect(), kCornerRadius, kCornerRadius);
    painter.setClipPath(clipPath);

    if (_sourcePixmap.isNull())
        return;

    // QPainter smooth transforms alone undersample large reductions. Pre-filter
    // the original image to physical output pixels, not logical widget pixels.
    const qreal dpr = devicePixelRatioF();
    const QSize pixelSize(qMax(1, qRound(width() * dpr)),
                          qMax(1, qRound(height() * dpr)));
    if (_scaledPixmap.isNull() || _cachePixelSize != pixelSize || _cacheDpr != dpr) {
        const QImage original = _sourcePixmap.toImage();
        const int side = qMin(original.width(), original.height());
        const QImage cropped = original.copy((original.width() - side) / 2,
                                             (original.height() - side) / 2, side, side);
        _scaledPixmap = QPixmap::fromImage(cropped.scaled(
            pixelSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        _scaledPixmap.setDevicePixelRatio(dpr);
        _cachePixelSize = pixelSize;
        _cacheDpr = dpr;
    }
    // Explicit logical target handles fractional DPR rounding at the edges.
    painter.drawPixmap(QRectF(rect()), _scaledPixmap, QRectF(_scaledPixmap.rect()));
}

void AvatarButton::resizeEvent(QResizeEvent *event)
{
    QPushButton::resizeEvent(event);
    recalcSizeAndPixmap();
}
