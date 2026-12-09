#include "Core/Theme/ThemeModeController.h"
#include "Core/UiFont.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/ResponsiveLayout.h"
//
// Created by TX on 2026/6/12.
//

#include "BasicFramework.h"

#include <QApplication>
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QResizeEvent>
#include <QVBoxLayout>

#include "ContentWidget.h"
#include "Core/ResourceManager/ResourceManager.h"
#include "Core/SizeManager/SizeManager.h"
#include "Widgets/BannerCarouselWidget/BannerCarouselWidget.h"
#include "Widgets/TypewriterLabel/TypewriterLabel.h"
#include "Widgets/WaveWidget/WaveWidget.h"


BasicFramework::BasicFramework(QWidget *parent) :
    ScrollArea(parent),
    _scrollContent(new QWidget(this)),
    _vboxLayout(new QVBoxLayout(_scrollContent)),
    _bannerCarousel(new BannerCarouselWidget(_scrollContent)),
    _bannerVboxLayout(new QVBoxLayout(_bannerCarousel)),
    _bannerTitle(new QLabel(_bannerCarousel)),
    _typewriterLabel(new TypewriterLabel(_bannerCarousel)),
    _content(new ContentWidget(_scrollContent)),
    _wave(new WaveWidget(_bannerCarousel))
{
    setWidget(_scrollContent);
    setWidgetResizable(true);

    connect(SizeManager::manager(), &SizeManager::layoutMetricsChanged, this, &BasicFramework::applyLayout);
    connect(&ResourceManager::manager(), &ResourceManager::bannerLoading, _bannerCarousel, &BannerCarouselWidget::beginLoading);
    connect(&ResourceManager::manager(), &ResourceManager::bannerImageReady, _bannerCarousel, &BannerCarouselWidget::setImage);
    connect(_bannerCarousel, &BannerCarouselWidget::nextImageNeeded, &ResourceManager::manager(), &ResourceManager::loadNextBannerImage);
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this, [this] {
        if (_bannerReady)
            requestBanner();
    });
    connect(&ResourceManager::manager(), &ResourceManager::allFontsLoaded, this, &BasicFramework::initMainUI);
    // 首页数据到达后更新 Banner 标题与副标题；字体加载完成前也允许先写入文本。
    connect(_content, &ContentWidget::homeTextChanged, this, [this](const QString &title, const QStringList &subtitles) {
        if (!title.isEmpty())
            _bannerTitle->setText(title);
        if (!subtitles.isEmpty())
        {
            _typewriterLabel->setTexts(subtitles);
            _typewriterLabel->start();
        }
    });
    ResourceManager::manager().loadFonts();
}

void BasicFramework::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    if (_bannerMobile != metrics.stacked)
    {
        _bannerMobile = metrics.stacked;
        if (_bannerReady)
            requestBanner();
    }
    _content->applyLayout(metrics);
    _bannerCarousel->setFixedHeight(metrics.bannerHeight);
    _wave->setFixedHeight(metrics.waveHeight);
    _wave->setAnimationEnabled(metrics.waveHeight > 0);
    QFont title = _bannerTitle->font();
    title.setPixelSize(metrics.titleSize);
    _bannerTitle->setFont(title);
    QFont subtitle = _typewriterLabel->font();
    subtitle.setPixelSize(metrics.subtitleSize);
    _typewriterLabel->setFont(subtitle);
}

void BasicFramework::initMainUI()
{
    _vboxLayout->setSpacing(0);
    _vboxLayout->setContentsMargins(0, 0, 0, 0);
    _vboxLayout->addWidget(_bannerCarousel);
    _vboxLayout->addWidget(_content);

    _bannerCarousel->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Fixed);

    _bannerVboxLayout->setSpacing(0);
    _bannerVboxLayout->setContentsMargins(0, 0, 0, 0);
    _bannerVboxLayout->addStretch(1);
    _bannerVboxLayout->addWidget(_bannerTitle);
    _bannerVboxLayout->addWidget(_typewriterLabel);
    _bannerVboxLayout->addStretch(1);
    _bannerVboxLayout->addWidget(_wave);

    _bannerTitle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    _typewriterLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    _wave->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Fixed);

    // Match the reference body/CJK font stack. Use logical pixels, like CSS px.
    QFont indexFont = UiFont::make(16);
    indexFont.setFamilies({QStringLiteral("Outfit"), QStringLiteral("Yozai Medium")});
    indexFont.setPixelSize(16);
    QApplication::setFont(indexFont);
    QPalette typewriterPal = _typewriterLabel->palette();
    typewriterPal.setColor(QPalette::ColorRole::WindowText, Palette::instance()[ColorRole::BannerText]);
    QPalette titlePal = _bannerTitle->palette();
    titlePal.setColor(QPalette::ColorRole::WindowText, Palette::instance()[ColorRole::BannerText]);

    _typewriterLabel->setFont(indexFont);
    _typewriterLabel->setPalette(typewriterPal);
    _typewriterLabel->start();

    _bannerTitle->setFont(indexFont);
    _bannerTitle->setPalette(titlePal);
    _bannerTitle->setAlignment(Qt::AlignmentFlag::AlignCenter);
    _bannerTitle->setMinimumWidth(0);
    _bannerTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    _typewriterLabel->setMinimumWidth(0);
    _typewriterLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Maximum);
    _bannerTitle->setText(QStringLiteral("Shirone"));

    auto *shadow = new QGraphicsDropShadowEffect(_bannerTitle);
    shadow->setOffset(2, 2);
    shadow->setBlurRadius(12);
    shadow->setColor(Palette::instance()[ColorRole::BannerShadow]);
    _bannerTitle->setGraphicsEffect(shadow);

#ifdef Q_OS_WIN
    resize(1000, 562);
#endif

    applyLayout(SizeManager::manager()->metrics());
    _bannerReady = true;
    requestBanner();
    _content->start();
}

void BasicFramework::requestBanner()
{
    ResourceManager::manager().loadBanner(_bannerMobile, ThemeModeController::controller().isAppDark());
}
