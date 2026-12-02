//
// Created by TX on 2026/6/23.
//

#ifndef MIZUKI_QT_AVATARBUTTON_H
#define MIZUKI_QT_AVATARBUTTON_H

#include <QPushButton>

/**
 * 头像按钮 — 圆形图片 + 可点击跳转
 *
 * 参考 Mizuki 博客 Profile 卡片的头像区域：
 *   - 不绘制 QPushButton 默认样式，只在 paintEvent 中绘制图片
 *   - 12px 圆角、等比缩放居中显示
 *   - 缩放依据控件实际尺寸，由 resizeEvent 和新图片到达触发
 */
class AvatarButton : public QPushButton
{
    Q_OBJECT

public:
    explicit AvatarButton(QWidget *parent);

    /// 设置原始头像图片
    void setAvatarPixmap(const QPixmap &pixmap);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private slots:
    /// 保持正方形，并按实际宽度更新图片缓存
    void recalcSizeAndPixmap();

private:
    QPixmap _sourcePixmap;   // 原始图片
    QPixmap _scaledPixmap;   // 缩放缓存
};

#endif //MIZUKI_QT_AVATARBUTTON_H
