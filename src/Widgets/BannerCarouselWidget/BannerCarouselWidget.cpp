//
// Created by TX on 2025/10/15.
//

#include "BannerCarouselWidget.h"

#include <QPainter>
#include <QEvent>
#include <QVariantAnimation>


constexpr int aniDuration = 4200;
constexpr qreal kZoomStart = 1.03;
constexpr qreal kZoomEnd = 1.13;
constexpr int fadeOutDuration = 1200;
constexpr int kOpacityFadeOutStart = 3000;


BannerCarouselWidget::BannerCarouselWidget(QWidget *parent) :
    QWidget(parent),
    _zoomAni{new QVariantAnimation(this), new QVariantAnimation(this)},
    _opacityAni{new QVariantAnimation(this)}
{
    _resizeTimer.setSingleShot(true);
    _resizeTimer.setInterval(100);
    connect(&_resizeTimer, &QTimer::timeout, this, &BannerCarouselWidget::rebuildCaches);


    // 两张图各自的放大动画
    for (const auto i: _zoomAni)
    {
        i->setDuration(aniDuration);
        i->setStartValue(kZoomStart);
        i->setEndValue(kZoomEnd);
    }
    connect(_zoomAni[0], &QVariantAnimation::valueChanged, this, &BannerCarouselWidget::onZoom0Changed);
    connect(_zoomAni[1], &QVariantAnimation::valueChanged, this, &BannerCarouselWidget::onZoom1Changed);

    // 透明度动画
    _opacityAni->setDuration(fadeOutDuration);
    _opacityAni->setStartValue(1.0);
    _opacityAni->setEndValue(0.0);
    connect(_opacityAni, &QVariantAnimation::valueChanged, this, &BannerCarouselWidget::onOpacityChanged);
    connect(_opacityAni, &QVariantAnimation::finished, this, &BannerCarouselWidget::onOpacityFinished);

    // 淡入淡出计时器：3000ms 后触发图片切换
    _fadeInOutTimer.setSingleShot(true);
    _fadeInOutTimer.setInterval(kOpacityFadeOutStart);
    connect(&_fadeInOutTimer, &QTimer::timeout, this, &BannerCarouselWidget::onFadeOutStart);
}

void BannerCarouselWidget::setPixmap(const QPixmap &pixmap)
{
    // 首次填入当前槽位，后续填入备用槽位（覆盖旧图）
    const int slot = !_images[_current].hasSource() ? _current : (1 - _current);
    _images[slot].setSource(pixmap.toImage());

    // 首张图到达且动画尚未启动 → 正式开播
    if (slot == static_cast<int>(_current) && _zoomAni[_current]->state() != QAbstractAnimation::Running)
        startZoomAnimation();
}

void BannerCarouselWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);

    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setClipRect(rect());

    // 先画新图（底层），再画正在淡出的旧图（上层）
    for (const int idx: {static_cast<int>(_current), _fadeOutIdx})
    {
        if (idx < 0 || _images[idx].pixmap().isNull())
            continue;

        const qreal drawOpacity = (idx == _fadeOutIdx) ? _opacity : 1.0;
        if (drawOpacity <= 0.0)
            continue;

        const QSizeF effectiveSz = QSizeF(size()) * (kZoomEnd * _currentScale[idx]);
        const QRectF target(QPointF((width() - effectiveSz.width()) / 2.0,
                                    (height() - effectiveSz.height()) / 2.0), effectiveSz);
        painter.save();
        painter.setOpacity(drawOpacity);
        const auto &pixmap = _images[idx].pixmap();
        painter.drawPixmap(target, pixmap, QRectF(pixmap.rect()));
        painter.restore();
    }
}

void BannerCarouselWidget::onZoom0Changed(const QVariant &value)
{
    if (_images[0].pixmap().isNull())
        return;
    _currentScale[0] = value.toReal() / kZoomEnd;
    update();
}

void BannerCarouselWidget::onZoom1Changed(const QVariant &value)
{
    if (_images[1].pixmap().isNull())
        return;
    _currentScale[1] = value.toReal() / kZoomEnd;
    update();
}

void BannerCarouselWidget::onOpacityChanged(const QVariant &value)
{
    _opacity = value.toReal();
    update();
}

void BannerCarouselWidget::onOpacityFinished()
{
    _fadeOutIdx = -1;
    _opacity = 1.0;
    update();
}

void BannerCarouselWidget::restartCurrentAnimation()
{
    _fadeInOutTimer.stop();
    _opacityAni->stop();
    for (const auto i: _zoomAni)
        i->stop();
    _fadeOutIdx = -1;
    _opacity = 1.0;



    if (!_images[_current].hasSource())
        return;
    _images[_current].rebuild(size() * kZoomEnd, devicePixelRatioF());
    _zoomAni[_current]->start();
    _fadeInOutTimer.start();
}

// 图片切换专用：不停旧动画，仅重建当前槽位缓存 + 启动 zoom + emit nextImageNeeded
void BannerCarouselWidget::restartZoomForCurrent()
{
    if (!_images[_current].hasSource())
        return;
    _images[_current].rebuild(size() * kZoomEnd, devicePixelRatioF());
    _zoomAni[_current]->start();
    _fadeInOutTimer.start();
    emit nextImageNeeded();
}

// 完整轮播启动 — 重置动画 + 通知外部预加载下一张
void BannerCarouselWidget::startZoomAnimation()
{
    restartCurrentAnimation();
    emit nextImageNeeded();
}

void BannerCarouselWidget::onFadeOutStart()
{
    // 备用槽位无图则停在当前图，仅重启放大动画
    if (!_images[1 - _current].hasSource())
    {
        startZoomAnimation();
        return;
    }
    _fadeOutIdx = _current;
    _current = !_current;
    restartZoomForCurrent(); // 不停旧图 zoom/opacity，仅构建新图缓存 + 启动新 zoom
    _opacityAni->start(); // 旧图开始 1→0 淡出
}

void BannerCarouselWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    _resizeTimer.start();
}

void BannerCarouselWidget::rebuildCaches()
{
    for (auto &image : _images)
        image.rebuild(size() * kZoomEnd, devicePixelRatioF());
    update();
}
bool BannerCarouselWidget::event(QEvent *event)
{
    const bool handled = QWidget::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange) _resizeTimer.start();
    return handled;
}
