#include "BannerCarouselWidget.h"
#include "Core/AppResources/AppResources.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/Theme/ThemeModeController.h"
#include <QEvent>
#include <QNetworkReply>
#include <QPainter>

namespace
{
constexpr int IntervalMs = 6000;     // 切换间隔
constexpr int FadeDurationMs = 1200; // 渐变时长
constexpr qreal ZoomStart = 1.03;    // 起始放大倍率
constexpr qreal ZoomEnd = 1.13;      // 结束放大倍率
} // namespace

BannerCarouselWidget::BannerCarouselWidget(QWidget *parent) : QWidget(parent)
{
    _resizeTimer.setSingleShot(true);
    _resizeTimer.setInterval(100);
    connect(&_resizeTimer, &QTimer::timeout, this, &BannerCarouselWidget::rebuildCaches);
    _interval.setSingleShot(true);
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
        requestNextImage();
        update();
    });
    connect(&AppResources::instance(), &AppResources::imageReady, this, &BannerCarouselWidget::onImageReady);
    connect(&AppResources::instance(), &AppResources::ready, this, &BannerCarouselWidget::updateSources);
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this,
            &BannerCarouselWidget::updateSources);
    connect(SizeManager::manager(), &SizeManager::layoutMetricsChanged, this,
            &BannerCarouselWidget::updateSources);
    if (AppResources::instance().isReady())
        updateSources();
}

BannerCarouselWidget::~BannerCarouselWidget()
{
    cancelRequest();
}

void BannerCarouselWidget::cancelRequest()
{
    const auto reply = _reply;
    _reply = nullptr;
    _requestedUrl.clear();
    if (reply)
        reply->abort();
}

void BannerCarouselWidget::updateSources()
{
    auto &resources = AppResources::instance();
    if (!resources.isReady())
        return;
    const auto &urls = resources.bannerImages(SizeManager::manager()->metrics().stacked,
                                              ThemeModeController::controller().isAppDark());
    if (_urls == urls)
        return;
    cancelRequest();
    _urls = urls;
    _lastUrl.clear();
    _nextIndex = 0;
    if (_urls.isEmpty())
    {
        stopPlayback();
        return;
    }
    beginLoading();
    requestNextImage();
}

void BannerCarouselWidget::requestNextImage()
{
    cancelRequest();
    if (_urls.isEmpty() || (_urls.size() == 1 && _urls.first() == _lastUrl))
        return;
    if (_urls[_nextIndex] == _lastUrl)
        _nextIndex = (_nextIndex + 1) % _urls.size();
    const auto url = _urls[_nextIndex];
    _nextIndex = (_nextIndex + 1) % _urls.size();
    _requestedUrl = url;
    _reply = AppResources::instance().requestImage(url, this, 0);
}

void BannerCarouselWidget::onImageReady(QObject *requester, const QUrl &url, const QPixmap &image)
{
    if (requester != this || url != _requestedUrl)
        return;
    _reply = nullptr;
    const bool first = _lastUrl.isEmpty();
    _lastUrl = url;
    setImage(image, first, _urls.size() > 1);
}

void BannerCarouselWidget::beginLoading()
{
    stopPlayback();
    _images[1 - _current] = {};
    _nextReady = false;
    _waitingForNext = true;
    if (isVisible())
        _interval.start();
}

void BannerCarouselWidget::stopPlayback()
{
    _interval.stop();
    _fade.stop();
    _zoom.stop();
    _previous = -1;
    _hasMore = false;
    _waitingForNext = false;
    rebuildCaches();
}

void BannerCarouselWidget::setImage(const QPixmap &image, bool first, bool hasMore)
{
    _hasMore = hasMore;
    if (first)
    {
        _images[_current].setSource(image.toImage());
        _interval.stop();
        _waitingForNext = false;
        rebuildCaches();
        updatePlayback();
        if (_hasMore)
            requestNextImage();
        return;
    }
    _images[1 - _current].setSource(image.toImage());
    _nextReady = true;
    rebuildCaches();
    if (_waitingForNext && isVisible())
        advance();
}

void BannerCarouselWidget::updatePlayback()
{
    if (isVisible() && (_hasMore || _waitingForNext))
    {
        _interval.start();
        if (!_waitingForNext)
            _zoom.start();
    }
}

void BannerCarouselWidget::advance()
{
    if (!_nextReady)
    {
        _waitingForNext = true;
        _zoom.stop();
        _interval.start();
        requestNextImage();
        return;
    }
    _waitingForNext = false;
    _nextReady = false;
    _previousScale = _zoom.currentValue().toReal();
    _previous = _current;
    _current = 1 - _current;
    _zoom.start();
    _fade.start();
    _interval.start();
}

void BannerCarouselWidget::rebuildCaches()
{
    for (auto &image : _images)
        image.rebuild(size() * (_hasMore ? ZoomEnd : 1.0), devicePixelRatioF());
    update();
}

void BannerCarouselWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int index : {_current, _previous})
    {
        if (index < 0 || index >= _images.size())
            continue;
        const auto &image = _images[index].pixmap();
        if (image.isNull())
            continue;
        painter.setOpacity(index == _previous ? _fade.currentValue().toReal() : 1.0);
        const qreal scale = !_hasMore            ? 1.0
                            : index == _previous ? _previousScale
                                                 : _zoom.currentValue().toReal();
        const QSizeF drawn = QSizeF(size()) * scale;
        const QRectF target(QPointF((width() - drawn.width()) / 2, (height() - drawn.height()) / 2), drawn);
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
    const bool interruptedFade = _previous >= 0;
    _previous = -1;
    if (interruptedFade && _hasMore)
        requestNextImage();
}

void BannerCarouselWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updatePlayback();
}
