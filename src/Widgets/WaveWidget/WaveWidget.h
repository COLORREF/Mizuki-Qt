//
// Created by TX on 2026/6/17.
//

#ifndef GITHUBPAGE_WAVEWIDGET_H
#define GITHUBPAGE_WAVEWIDGET_H
#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

/*
 * 首页波浪动画：对齐 Shirone 的 BannerWaves.astro，四层交替使用两种贝塞尔波形。
 * - 一个 QTimer 驱动全部图层，单调时钟分别计算各层周期与方向。
 * - 路径预渲染为带透明度的高 DPI Pixmap，逐帧只平移缓存，不重新构建路径。
 * - 768px 以下降低波形高度与远层透明度；容器高度由 ResponsiveLayout 统一计算。
 * - 主题切换重建颜色缓存，尺寸变化防抖重建缓存，并保留动画相位。
 */
class WaveWidget : public QWidget
{
    Q_OBJECT
public:
    explicit WaveWidget(QWidget *parent);
    void setAnimationEnabled(bool enabled); // 隐藏时停止计时器并释放图层缓存。
    void setCompact(bool compact); // 使用视口断点，避免受控件宽度和滚动条影响。
protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
private:
    void restartCurrentAnimation(); // 重建缓存并恢复驱动，不重置正在运行的时钟。
    void updateFillColors(); // PageBg 叠加各层透明度，响应主题与紧凑模式变化。
    void recalcOffsets(); // 按各层周期计算水平偏移，保留亚像素位置。
    void renderLayer(); // 按 SVG 坐标与设备像素比生成四层缓存。
    QTimer _resizeTimer; // 100ms 防抖，避免连续调整窗口时反复构建路径。
    QTimer _tickTimer; // 桌面约 58fps，WASM 约 33fps。
    QElapsedTimer _elapsed; // 所有图层共用的单调时间源。
    QPixmap _pixmaps[4]; // 覆盖可见区域及额外一个周期，保证平移时没有空边。
    qreal _offsets[4] = {}; // 包含 SVG 左侧 -6% 溢出和图层相位。
    QColor _colors[4]; // RGB 来自 PageBg，Alpha 随图层和断点变化。
    bool _animationEnabled = false;
    bool _compact = false;
};

#endif // GITHUBPAGE_WAVEWIDGET_H
