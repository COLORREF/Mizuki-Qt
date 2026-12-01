#include "Core/SizeManager/ResponsiveLayout.h"
#include <QLabel>
//
// Created by TX on 2026/6/23.
//

// You may need to build the project (run Qt uic code generator) to get "ui_ContentWidget.h" resolved

#include "ContentWidget.h"

#include <algorithm>

#include <QPainter>
#include <QVBoxLayout>

#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/Theme/ThemeModeController.h"
#include "Widgets/ProfileCard/ProfileCard.h"

ContentWidget::ContentWidget(QWidget *parent) :
    QWidget(parent),
    _contentLayout(new QHBoxLayout(this)),
    _parcel(new QWidget(this)),
    _parcelLayout(new QHBoxLayout(_parcel)),
    _leftBar(new QWidget(_parcel)),
    _middleBar(new QWidget(_parcel)),
    _rightBar(new QWidget(_parcel)),
    _leftBarLayout(new QVBoxLayout(_leftBar)),
    _profileCard(new ProfileCard(_leftBar))
{
    _contentLayout->setContentsMargins(0, 0, 0, 0);
    _contentLayout->setSpacing(0);

    constexpr QSizePolicy parcel_policy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    _parcel->setSizePolicy(parcel_policy);
    _parcel->setMaximumWidth(ResponsiveLayout::PageWidth);
    _middleBar->setMinimumWidth(0);

    _parcelLayout->setSpacing(15);
    _parcelLayout->setContentsMargins(13, 0, 13, 0);

    constexpr QSizePolicy leftBar_policy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Preferred);
    _leftBar->setSizePolicy(leftBar_policy);
    constexpr QSizePolicy middleBar_policy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    _middleBar->setSizePolicy(middleBar_policy);
    constexpr QSizePolicy rightBar_policy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Preferred);
    _rightBar->setSizePolicy(rightBar_policy);

    _parcelLayout->addWidget(_leftBar);
    _parcelLayout->addWidget(_middleBar);
    _parcelLayout->addWidget(_rightBar);

    auto *spacer_left = new QSpacerItem(40, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
    auto *spacer_right = new QSpacerItem(40, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
    _contentLayout->addItem(spacer_left);
    _contentLayout->addWidget(_parcel);
    _contentLayout->setStretch(1, 1);
    _contentLayout->addItem(spacer_right);


    _leftBarLayout->setContentsMargins(0, 0, 0, 0);
    _leftBarLayout->setSpacing(0);
    _leftBarLayout->addWidget(_profileCard);
    _leftBarLayout->addItem(new QSpacerItem(40, 20, QSizePolicy::Policy::Preferred, QSizePolicy::Policy::Expanding));

    auto *posts = new QVBoxLayout(_middleBar);
    auto *right = new QVBoxLayout(_rightBar);
    posts->setContentsMargins(0, 0, 0, 0);
    right->setContentsMargins(0, 0, 0, 0);
    posts->setSpacing(ResponsiveLayout::Gap);
    right->setSpacing(ResponsiveLayout::Gap);
    auto addPlaceholder = [this](QVBoxLayout *layout, const QString &text, int height) {
        auto *block = new QLabel(text, this);
        block->setAlignment(Qt::AlignCenter);
        block->setMinimumWidth(0);
        block->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        block->setFixedHeight(height);
        auto recolor = [block]() {
            block->setStyleSheet(QString("background:%1; color:%2; border-radius:16px;")
                .arg(Palette::instance()[ColorRole::CardBg].name(),
                     Palette::instance()[ColorRole::ContentMeta].name()));
        };
        connect(&Palette::instance(), &Palette::appColorChange, block, recolor);
        recolor();
        layout->addWidget(block);
    };
    for (int i = 1; i <= 3; ++i)
        addPlaceholder(posts, QStringLiteral("文章卡片 %1").arg(i), 240);
    addPlaceholder(right, QStringLiteral("站点统计"), 160);
    addPlaceholder(right, QStringLiteral("日历"), 280);
    addPlaceholder(right, QStringLiteral("分类"), 180);
    posts->addStretch();
    right->addStretch();
    setSize();

    // 色相 / 主题切换 → 重绘背景
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ContentWidget::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this, QOverload<>::of(&ContentWidget::update));
    connect(SizeManager::manager(), &SizeManager::sizeAdjustmentCompleted, this, &ContentWidget::setSize);
}

ContentWidget::~ContentWidget() {}

void ContentWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setPen(Qt::PenStyle::NoPen);
    painter.fillRect(rect(), Palette::instance()[ColorRole::PageBg]);
}

void ContentWidget::setSize() const
{
    const auto metrics = ResponsiveLayout::forWidth(window()->width());
    _parcelLayout->setSpacing(ResponsiveLayout::Gap);
    _parcelLayout->setContentsMargins(metrics.margin, 16, metrics.margin, 16);
    _leftBar->setVisible(metrics.leftVisible);
    _rightBar->setVisible(metrics.rightVisible);
    _leftBar->setFixedWidth(ResponsiveLayout::SidebarWidth);
    _rightBar->setFixedWidth(ResponsiveLayout::SidebarWidth);
}
