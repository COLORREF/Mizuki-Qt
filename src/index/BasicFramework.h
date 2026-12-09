//
// Created by TX on 2026/6/12.
//

#ifndef GITHUBPAGE_BASICFRAMEWORK_H
#define GITHUBPAGE_BASICFRAMEWORK_H

#include "Core/SizeManager/ResponsiveLayout.h"
#include <QLabel>
#include <QVBoxLayout>

#include "Widgets/ScrollArea/ScrollArea.h"

class ContentWidget;
class TypewriterLabel;
class WaveWidget;
class BannerCarouselWidget;
class BannerTextLabel;

class BasicFramework : public ScrollArea
{
    Q_OBJECT
    friend class Widget;

  public:
    explicit BasicFramework(QWidget *parent);

  private:
    QWidget *_scrollContent;
    QVBoxLayout *_vboxLayout;
    BannerCarouselWidget *_bannerCarousel = nullptr;
    QVBoxLayout *_bannerVboxLayout = nullptr;
    BannerTextLabel *_bannerTitle = nullptr;
    TypewriterLabel *_typewriterLabel = nullptr;
    ContentWidget *_content = nullptr;
    WaveWidget *_wave = nullptr;

  private:
    void applyLayout(const ResponsiveLayout::Metrics &metrics);

  private slots:
    void initMainUI();
};

#endif // GITHUBPAGE_BASICFRAMEWORK_H
