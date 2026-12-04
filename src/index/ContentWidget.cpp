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
#include "Core/SizeManager/UiMetrics.h"
#include "Core/Theme/ThemeModeController.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"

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
    _parcel->setMaximumWidth(UiMetrics::PageWidth);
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
    posts->setSpacing(UiMetrics::Gap);
    right->setSpacing(UiMetrics::Gap);
    auto addPlaceholder = [this](QVBoxLayout *layout, const QString &text, int height) {
        auto *block = new QLabel(text, this);
        block->setObjectName("layoutPlaceholder");
        block->setProperty("cardRadius", UiMetrics::CardRadius);
        block->setAlignment(Qt::AlignCenter);
        block->setMinimumWidth(0);
        block->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        block->setFixedHeight(height);
        auto recolor = [block]() {
            block->setStyleSheet(QString("background:%1; color:%2; border-radius:%3px;")
                .arg(Palette::instance()[ColorRole::CardBg].name(),
                     Palette::instance()[ColorRole::ContentMeta].name()).arg(block->property("cardRadius").toInt()));
        };
        connect(&Palette::instance(), &Palette::appColorChange, block, recolor);
        recolor();
        layout->addWidget(block);
    };
    for (int i = 1; i <= 3; ++i)
        addPlaceholder(posts, QStringLiteral("文章卡片 %1").arg(i), 240);
    addPlaceholder(right, QStringLiteral("站点统计"), 160);
    addPlaceholder(right, QStringLiteral("日历"), 280);
    // 静态展示数据，后续可由页面传入实际内容。
    right->addWidget(new CategoriesCard({{"技术", 8}, {"生活", 5}, {"随笔", 3}, {"旅行", 2}}, _rightBar));
    right->addWidget(new TagsCard({"Astro", "Shirone", "Markdown", "教程", "日常", "摄影", "设计", "开源"}, _rightBar));
    posts->addStretch();
    right->addStretch();


    // 色相 / 主题切换 → 重绘背景
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ContentWidget::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this, QOverload<>::of(&ContentWidget::update));
}

ContentWidget::~ContentWidget() {}

void ContentWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setPen(Qt::PenStyle::NoPen);
    painter.fillRect(rect(), Palette::instance()[ColorRole::PageBg]);
}

void ContentWidget::applyLayout(const ResponsiveLayout::Metrics &metrics) const
{
    _parcelLayout->setSpacing(metrics.gap);
    _parcelLayout->setContentsMargins(metrics.margin, metrics.gap, metrics.margin, metrics.gap);
    for (QWidget *column : {_middleBar, _rightBar})
        column->layout()->setSpacing(metrics.gap);
    for (auto *block : findChildren<QLabel *>("layoutPlaceholder")) {
        block->setProperty("cardRadius", metrics.cardRadius);
        block->setStyleSheet(QString("background:%1; color:%2; border-radius:%3px;")
            .arg(Palette::instance()[ColorRole::CardBg].name(),
                 Palette::instance()[ColorRole::ContentMeta].name()).arg(metrics.cardRadius));
    }
    _leftBar->setVisible(metrics.leftVisible);
    _rightBar->setVisible(metrics.rightVisible);
    // Below lg, Shirone places the primary sidebar after the main content.
    _parcelLayout->setDirection(metrics.stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    _parcelLayout->removeWidget(_leftBar);
    _parcelLayout->insertWidget(metrics.stacked ? 1 : 0, _leftBar);
    _leftBar->setMinimumWidth(metrics.stacked ? 0 : UiMetrics::SidebarWidth);
    _leftBar->setMaximumWidth(metrics.stacked ? QWIDGETSIZE_MAX : UiMetrics::SidebarWidth);
    _rightBar->setFixedWidth(UiMetrics::SidebarWidth);
}
