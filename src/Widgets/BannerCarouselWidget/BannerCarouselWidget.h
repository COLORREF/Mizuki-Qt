#ifndef MIZUKI_QT_BANNERCAROUSELWIDGET_H
#define MIZUKI_QT_BANNERCAROUSELWIDGET_H
#include "ImageProcessing/ImageRenderCache.h"
#include <QList>
#include <QNetworkReply>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariantAnimation>
#include <QQuickWidget>
#include <array>

// 两个槽位交替显示，淡出结束后才复用旧槽位预加载下一张。
class BannerCarouselWidget : public QWidget
{
    Q_OBJECT
    friend class TestNetwork;

  public:
    explicit BannerCarouselWidget(QWidget *parent = nullptr);

    ~BannerCarouselWidget() override;
    [[nodiscard]] QImage grabFramebuffer() const { return _view->grabFramebuffer(); }

  private:
    void beginLoading();
    void setImage(const QPixmap &image, bool first, bool hasMore);
    void stopPlayback();

  protected:
    bool event(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void syncScene();
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;

  private:
    void rebuildCaches();

    void updateSources();
    void requestNextImage();
    void cancelRequest();
    QList<QUrl> _urls;
    QPointer<QNetworkReply> _reply;
    QUrl _lastUrl;
    int _nextIndex = 0;
    QUrl _requestedUrl;

  private slots:
    void advance();
    void onImageReady(QObject *requester, const QUrl &url, const QPixmap &image);

  private:
    void updatePlayback();

    std::array<ImageRenderCache, 2> _images;
    QQuickWidget *_view = nullptr;
    class BannerImageProvider *_provider = nullptr;
    int _imageRevision = 0;
    bool _hasMore = false;
    bool _nextReady = false;
    bool _waitingForNext = false;
    int _current = 0;
    int _previous = -1;
    QTimer _resizeTimer;
    QTimer _interval;
    QVariantAnimation _fade;    // 旧图从不透明过渡到透明
    QVariantAnimation _zoom;    // 当前图缓慢放大
    qreal _previousScale = 1.0; // 淡出时保留旧图的放大位置
};

#endif // MIZUKI_QT_BANNERCAROUSELWIDGET_H
