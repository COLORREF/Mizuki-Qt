//
// Created by TX on 2026/6/23.
//

#ifndef MIZUKI_QT_CONTENTWIDGET_H
#define MIZUKI_QT_CONTENTWIDGET_H

#include <QWidget>
#include "Core/SizeManager/ResponsiveLayout.h"

class QVBoxLayout;
class ProfileCard;
class QHBoxLayout;

class ContentWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ContentWidget(QWidget *parent);
    ~ContentWidget() override;
    void applyLayout(const ResponsiveLayout::Metrics &metrics) const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QHBoxLayout *_contentLayout;
    QWidget *_parcel;
    QHBoxLayout *_parcelLayout;
    QWidget *_leftBar;
    QWidget *_middleBar;
    QWidget *_rightBar;

    QVBoxLayout *_leftBarLayout;
    ProfileCard *_profileCard;


};


#endif //MIZUKI_QT_CONTENTWIDGET_H
