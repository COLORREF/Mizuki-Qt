#include "BannerCarouselWidget.h"
#include <QEvent>
#include <QPainter>

namespace
{
    constexpr int IntervalMs = 6000; // 切换间隔
    constexpr int FadeDurationMs = 1200; // 渐变时长
    constexpr qreal ZoomStart = 1.03; // 起始放大倍率
    constexpr qreal ZoomEnd = 1.13; // 结束放大倍率
}

BannerCarouselWidget::BannerCarouselWidget(QWidget *parent) : QWidget(parent)
{
    _resizeTimer.setSingleShot(true);
    _resizeTimer.setInterval(100);
    connect(&_resizeTimer, &QTimer::timeout, this, &BannerCarouselWidget::rebuildCaches);
    _interval.setInterval(IntervalMs);
    connect(&_interval, &QTimer::timeout, this, &BannerCarouselWidget::advance);
    _zoom.setDuration(IntervalMs);
    _zoom.setStartValue(ZoomStart);
    _zoom.setEndValue(ZoomEnd);
    connect(&_zoom, &QVariantAnimation::valueChanged, this, QOverload<>::of(&QWidget::update));
    _fade.setDuration(FadeDurationMs);
    _fade.setStartValue(1.0);
    _fade.setEndValue(0.0);
    connect(&_fade, &QVariantAnimation::valueChanged, this, QOverload<>::of(&QWidget::update));
    connect(&_fade, &QVariantAnimation::finished, this, [this] {
        _previous = -1;
        update();
    });
}

void BannerCarouselWidget::setImages(const QList<QPixmap> &images)
{
    _interval.stop();
    _fade.stop();
    _zoom.stop();
    _images.clear();
    for (const auto &image: images)
    {
        if (image.isNull())
            continue;
        ImageRenderCache cache;
        cache.setSource(image.toImage());
        _images.append(cache);
    }
    _current = 0;
    _previous = -1;
    rebuildCaches();
    updatePlayback();
}

void BannerCarouselWidget::updatePlayback()
{
    if (isVisible() && _images.size() > 1)
    {
        _interval.start();
        _zoom.start();
    }
    else
    {
        _interval.stop();
        _zoom.stop();
    }
}

void BannerCarouselWidget::advance()
{
    if (_images.size() < 2)
        return;
    _previousScale = _zoom.currentValue().toReal();
    _previous = _current;
    _current = (_current + 1) % _images.size();
    _zoom.start();
    _fade.start();
}

void BannerCarouselWidget::rebuildCaches()
{
    for (auto &image: _images)
        image.rebuild(size() * (_images.size() > 1 ? ZoomEnd : 1.0), devicePixelRatioF());
    update();
}

void BannerCarouselWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int index: {_current, _previous})
    {
        if (index < 0 || index >= _images.size())
            continue;
        const auto &image = _images[index].pixmap();
        if (image.isNull())
            continue;
        painter.setOpacity(index == _previous ? _fade.currentValue().toReal() : 1.0);
        const qreal scale = _images.size() < 2
                                ? 1.0
                                : index == _previous
                                      ? _previousScale
                                      : _zoom.currentValue().toReal();
        const QSizeF drawn = QSizeF(size()) * scale;
        const QRectF target(QPointF((width() - drawn.width()) / 2,
                                    (height() - drawn.height()) / 2), drawn);
        painter.drawPixmap(target, image, QRectF(image.rect()));
    }
}

void BannerCarouselWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    _resizeTimer.start();
}

bool BannerCarouselWidget::event(QEvent *event)
{
    const bool handled = QWidget::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange)
        _resizeTimer.start();
    return handled;
}

void BannerCarouselWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    _interval.stop();
    _fade.stop();
    _zoom.stop();
    _previous = -1;
}

void BannerCarouselWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updatePlayback();
}
