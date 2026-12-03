#pragma once
#include <QTimer>
#include <array>
#include <QWidget>
#include <QVariantAnimation>
#include "ImageProcessing/ImageRenderCache.h"

// 两个槽位交替显示，淡出结束后才复用旧槽位预加载下一张。
class BannerCarouselWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BannerCarouselWidget(QWidget *parent = nullptr);

    void beginLoading();
    void setImage(const QPixmap &image, bool first, bool hasMore);
    void stopPlayback();

signals:
    void nextImageNeeded();

protected:
    bool event(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void rebuildCaches();

    void advance();

    void updatePlayback();

    std::array<ImageRenderCache, 2> _images;
    bool _hasMore = false;
    bool _nextReady = false;
    bool _waitingForNext = false;
    int _current = 0;
    int _previous = -1;
    QTimer _resizeTimer;
    QTimer _interval;
    QVariantAnimation _fade; // 旧图从不透明过渡到透明
    QVariantAnimation _zoom; // 当前图缓慢放大
    qreal _previousScale = 1.0; // 淡出时保留旧图的放大位置
};
