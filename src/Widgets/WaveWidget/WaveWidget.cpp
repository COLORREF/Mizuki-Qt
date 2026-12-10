// Created by TX on 2026/6/17.

#include "WaveWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <cmath>
#include "Core/Paltette/Palette.h"

// 参考 Shirone BannerWaves.astro：viewBox="0 0 240 42"，SVG 宽112%、左右各溢出6%。
// haze / far / middle / near 使用 A / B / A / B 波形，交替向右、向左流动。
namespace {
constexpr qreal Period = 128.0; // SVG 坐标中的波长，不是控件逻辑像素。
constexpr qreal Duration[] = {7000, 10000, 13000, 18000}; // 各层周期，单位 ms。
constexpr qreal LayerY[] = {0, 4, 8, 12}; // SVG 单位的纵向平移，随 viewBox 一起缩放。
}

WaveWidget::WaveWidget(QWidget *parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    _resizeTimer.setSingleShot(true);
    _resizeTimer.setInterval(100);
    connect(&_resizeTimer, &QTimer::timeout, this, &WaveWidget::restartCurrentAnimation);
#ifdef __EMSCRIPTEN__
    _tickTimer.setInterval(30);
#else
    _tickTimer.setInterval(17);
#endif
    connect(&_tickTimer, &QTimer::timeout, this, &WaveWidget::recalcOffsets);
    connect(&Palette::instance(), &Palette::appColorChange, this, &WaveWidget::updateFillColors);
    hide(); // 等待首次统一尺寸通知后启用，避免提前生成无效缓存。
    updateFillColors();
}

void WaveWidget::setCompact(bool compact)
{
    if (_compact == compact) return;
    _compact = compact;
    updateFillColors();
}

void WaveWidget::updateFillColors()
{
    // 移动端只降低 haze / far 的透明度；middle / near 与桌面保持一致。
    const QColor base = Palette::instance()[ColorRole::PageBg];
    const qreal alpha[] = {_compact ? 0.18 : 0.25, _compact ? 0.36 : 0.48, 0.72, 1.0};
    for (int i = 0; i < 4; ++i) {
        _colors[i] = base;
        _colors[i].setAlphaF(alpha[i]);
    }
    renderLayer();
    update();
}

void WaveWidget::renderLayer()
{
    if (!_animationEnabled || width() <= 0 || height() <= 0) return;
    const qreal sx = width() * 1.12 / 240.0;
    const qreal dpr = devicePixelRatioF();
    // 额外保留一个周期供平移，末尾多留2px消除取整产生的空隙。
    const int cacheWidth = qCeil(width() * 1.12 + Period * sx) + 2;
    for (int i = 0; i < 4; ++i) {
        auto &pixmap = _pixmaps[i];
        pixmap = QPixmap(qCeil(cacheWidth * dpr), qCeil(height() * dpr));
        pixmap.setDevicePixelRatio(dpr); // 物理像素缓存，绘制时仍使用逻辑像素坐标。
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(sx, height() / 42.0);
        painter.translate(0, LayerY[i] + 42);
        painter.scale(1, _compact ? 0.72 : 1.0);
        painter.translate(0, -42); // 对应 transform-origin: 50% 100%，以底边为原点缩放。
        const bool inverted = i % 2;
        const qreal baseline = inverted ? 20 : 18;
        const qreal amplitude = inverted ? -12 : 14;
        QPainterPath path;
        path.moveTo(0, baseline);
        qreal end = 0;
        for (; end * sx < cacheWidth; end += Period) {
            // 每半周期一段三次贝塞尔，控制点与参考项目的1/8、3/8等位置一致。
            path.cubicTo(end + 16, baseline - amplitude, end + 48, baseline - amplitude,
                         end + 64, baseline);
            path.cubicTo(end + 80, baseline + amplitude, end + 112, baseline + amplitude,
                         end + 128, baseline);
        }
        path.lineTo(end, 60); // 参考路径闭合到 viewBox 下方，覆盖波形以下的背景。
        path.lineTo(0, 60);
        path.closeSubpath();
        painter.fillPath(path, _colors[i]);
    }
}

void WaveWidget::recalcOffsets()
{
    if (!_animationEnabled) return;
    const qreal periodPixels = Period * width() * 1.12 / 240.0;
    for (int i = 0; i < 4; ++i) {
        // 偶数层从 -period 移到0，奇数层反向；整周期回绕时波形连续。
        const qreal phase = std::fmod(_elapsed.elapsed() / Duration[i], 1.0);
        _offsets[i] = -width() * 0.06 - periodPixels * (i % 2 ? phase : 1.0 - phase);
    }
    update();
}

void WaveWidget::paintEvent(QPaintEvent *)
{
    if (!_animationEnabled) return;
    // 抗锯齿和路径填充已在缓存生成时完成，每帧仅按层次合成四张纹理。
    QPainter painter(this);
    for (int i = 0; i < 4; ++i)
        painter.drawPixmap(QPointF(_offsets[i], 0), _pixmaps[i]);
}

void WaveWidget::restartCurrentAnimation()
{
    if (!_animationEnabled) return;
    renderLayer();
    // 调整尺寸只重建缓存，不能把正在运行的各层相位重置到首帧。
    if (!_elapsed.isValid()) _elapsed.start();
    recalcOffsets();
    _tickTimer.start();
}

void WaveWidget::setAnimationEnabled(bool enabled)
{
    if (_animationEnabled == enabled) return;
    _animationEnabled = enabled;
    setVisible(enabled);
    if (enabled) restartCurrentAnimation();
    else {
        _tickTimer.stop();
        _resizeTimer.stop();
        _elapsed.invalidate();
        for (auto &pixmap : _pixmaps) pixmap = QPixmap();
    }
}

void WaveWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    _resizeTimer.start();
}
