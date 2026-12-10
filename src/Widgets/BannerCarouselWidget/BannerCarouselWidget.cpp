#include "BannerCarouselWidget.h"
#include "Core/AppResources/AppResources.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/Theme/ThemeModeController.h"
#include <QEvent>
#include <QNetworkReply>
#include <QQuickImageProvider>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQmlError>
#include <QDebug>

class BannerImageProvider : public QQuickImageProvider
{
public:
    BannerImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    std::array<QImage, 2> images;

    QImage requestImage(const QString &id, QSize *size, const QSize &) override
    {
        const QImage image = images[id.section('/', 0, 0).toInt() == 0 ? 0 : 1];
        if (size)
            *size = image.size();
        return image;
    }
};

namespace
{
    constexpr int IntervalMs = 6000; // 切换间隔
    constexpr int FadeDurationMs = 1200; // 渐变时长
    constexpr qreal ZoomStart = 1.03; // 起始放大倍率
    constexpr qreal ZoomEnd = 1.13; // 结束放大倍率
} // namespace

BannerCarouselWidget::BannerCarouselWidget(QWidget *parent) : QWidget(parent)
{
    _view = new QQuickWidget(this);
    _view->setAttribute(Qt::WA_TransparentForMouseEvents);
    _view->lower();
    connect(_view, &QQuickWidget::statusChanged, this, [this](QQuickWidget::Status status) {
        if (status == QQuickWidget::Error)
            for (const auto &error: _view->errors())
                qWarning().noquote() << "[BannerQuick]" << error.toString();
    });
    connect(_view, &QQuickWidget::sceneGraphError, this, [](auto, const QString &message) {
        qWarning().noquote() << "[BannerQuick] Scene graph initialization failed:" << message;
    });
    _provider = new BannerImageProvider;
    _view->engine()->addImageProvider(QStringLiteral("banner"), _provider);
    _view->setResizeMode(QQuickWidget::SizeRootObjectToView);
    _view->setSource(QUrl(QStringLiteral("qrc:/qml/BannerCarousel.qml")));
    _resizeTimer.setSingleShot(true);
    _resizeTimer.setInterval(100);
    connect(&_resizeTimer, &QTimer::timeout, this, &BannerCarouselWidget::rebuildCaches);
    _interval.setSingleShot(true);
    _interval.setInterval(IntervalMs);
    connect(&_interval, &QTimer::timeout, this, &BannerCarouselWidget::advance);
    _zoom.setDuration(IntervalMs + FadeDurationMs);
    _zoom.setStartValue(ZoomStart);
    _zoom.setEndValue(ZoomEnd);
    connect(&_zoom, &QVariantAnimation::valueChanged, this, &BannerCarouselWidget::syncScene);
    _fade.setDuration(FadeDurationMs);
    _fade.setStartValue(1.0);
    _fade.setEndValue(0.0);
    connect(&_fade, &QVariantAnimation::valueChanged, this, &BannerCarouselWidget::syncScene);
    connect(&_fade, &QVariantAnimation::finished, this, [this] {
        _previous = -1;
        requestNextImage();
        syncScene();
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
    _zoom.stop();
    _zoom.start();
    _fade.start();
    syncScene();
    _interval.start();
}

void BannerCarouselWidget::rebuildCaches()
{
    for (int i = 0; i < 2; ++i)
    {
        _images[i].rebuild(size() * (_hasMore ? ZoomEnd : 1.0), devicePixelRatioF());
        _provider->images[i] = _images[i].pixmap().toImage();
    }
    ++_imageRevision;
    syncScene();
}

void BannerCarouselWidget::syncScene()
{
    auto *root = _view->rootObject();
    if (!root)
        return;
    root->setProperty("currentSlot", _current);
    root->setProperty("previousSlot", _previous);
    root->setProperty("zoom", _hasMore ? _zoom.currentValue().toReal() : 1.0);
    root->setProperty("previousZoom", _previousScale);
    root->setProperty("fade", _fade.currentValue().toReal());
    root->setProperty("ready0", !_provider->images[0].isNull());
    root->setProperty("ready1", !_provider->images[1].isNull());
    root->setProperty("revision", _imageRevision);
}

void BannerCarouselWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    _view->setGeometry(rect());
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
