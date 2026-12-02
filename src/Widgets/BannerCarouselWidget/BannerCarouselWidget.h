#pragma once
#include <QTimer>
#include <QWidget>
#include <QVariantAnimation>
#include "ImageProcessing/ImageRenderCache.h"

// 客户端管理显示与动画，ResourceManager 提供有序的已解码图片
class BannerCarouselWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BannerCarouselWidget(QWidget *parent = nullptr);

    void setImages(const QList<QPixmap> &images);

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

    QList<ImageRenderCache> _images;
    int _current = 0;
    int _previous = -1;
    QTimer _resizeTimer;
    QTimer _interval;
    QVariantAnimation _fade; // 旧图从不透明过渡到透明
    QVariantAnimation _zoom; // 当前图缓慢放大
    qreal _previousScale = 1.0; // 淡出时保留旧图的放大位置
};
