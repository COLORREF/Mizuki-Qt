#pragma once
#include <QAbstractButton>
#include "Widgets/SvgIcon/SvgIcon.h"

// 卡片内的纯视觉按钮，导航或媒体行为由调用方决定。
class CardButton : public QAbstractButton
{
public:
    enum class Style { Plain, Filled, TonalText, Close };
    CardButton(SvgIcon::Kind icon, const QString &label, Style style, int size, QWidget *parent = nullptr);
    void setIconKind(SvgIcon::Kind icon);
protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
private:
    SvgIcon::Kind _icon;
    Style _style;
};
