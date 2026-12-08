#include "Core/SizeManager/ResponsiveLayout.h"
#include <QLabel>
//
// Created by TX on 2026/6/23.
//

// You may need to build the project (run Qt uic code generator) to get "ui_ContentWidget.h" resolved

#include "ContentWidget.h"
#include "Widgets/PostCard/PostCard.h"
#include "Core/ResourceManager/ResourceManager.h"

#include <algorithm>

#include <QPainter>
#include <QVBoxLayout>

#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/UiMetrics.h"
#include "Core/Theme/ThemeModeController.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/SeriesCard/SeriesCard.h"
#include "Widgets/CategoryBar/CategoryBar.h"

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

    auto *spacer_left = new QSpacerItem(0, 0, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
    auto *spacer_right = new QSpacerItem(0, 0, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
    _contentLayout->addItem(spacer_left);
    _contentLayout->addWidget(_parcel);
    _contentLayout->setStretch(1, 1);
    _contentLayout->addItem(spacer_right);


    _leftBarLayout->setContentsMargins(0, 0, 0, 0);
    _leftBarLayout->setSpacing(UiMetrics::Gap);
    _leftBarLayout->addWidget(_profileCard);
    auto *music = new MusicPlayerCard({QStringLiteral("口笛で愛は歌えない"), "Dazbee", 241}, _leftBar);
    _leftBarLayout->addWidget(music);
    connect(&ResourceManager::manager(), &ResourceManager::demoMusicCoverReady, music, &MusicPlayerCard::setCover);
    ResourceManager::manager().loadDemoMusicCover();
    _leftBarLayout->addWidget(new AnnouncementCard("The only way to do great work is to love what you do", _leftBar));


    auto *posts = new QVBoxLayout(_middleBar);
    auto *right = new QVBoxLayout(_rightBar);
    posts->setContentsMargins(0, 0, 0, 0);
    right->setContentsMargins(0, 0, 0, 0);
    posts->setSpacing(UiMetrics::Gap);
    right->setSpacing(UiMetrics::Gap);
    const QList<CategoryItem> categories = {{QStringLiteral("例子"), 7}, {QStringLiteral("指南"), 13}};
    posts->addWidget(new CategoryBar(categories, _middleBar));
    // TODO: UI 原型示例，正式文章列表接入后由文章数据生成。
    auto *guide = new PostCard({"Shirone Authoring & Usage Guide", "2026-08-26", "Guides", "648 字",
        "A comprehensive guide to post authoring, frontmatter schema, Markdown extensions, encryption, and media in Shirone.",
        {"Shirone", "Guide", "Markdown", "M3E", "Blogging"}, true, false, true}, _middleBar);
    posts->addWidget(guide);
    posts->addWidget(new PostCard({"Password Protection and Post Encryption Demo", "2026-08-20", "Examples", "",
        "该文章内容已加密，请输入密码后查看。", {"Demo", "Security", "Encryption", "Markdown"}, true, true, false}, _middleBar));
    posts->addWidget(new PostCard({"Shirone Markdown Enhancements", "2026-08-19", "Guides", "18412 字",
        "Explore Shirone's custom Markdown extensions, expressive components, and authoring syntax.",
        {"Demo", "Markdown", "Extensions", "Theme", "Shirone"}, true, false, false}, _middleBar));
    connect(&ResourceManager::manager(), &ResourceManager::demoPostCoverReady, guide, &PostCard::setCover);
    ResourceManager::manager().loadDemoPostCover();
    using StatsIcon = SiteStatsItem::Icon;
    right->addWidget(new SiteStatsCard({
        {"文章", "18", StatsIcon::Article}, {"瞬间", "6", StatsIcon::Forum},
        {"分类", "4", StatsIcon::Folder}, {"标签", "8", StatsIcon::Tag},
        {"系列", "2", StatsIcon::Stories}, {"总字数", "24,680", StatsIcon::Edit},
        {"运行天数", "128", StatsIcon::CalendarMonth}, {"最近更新", "今天", StatsIcon::Update}
    }, _rightBar));
    const QDate today = QDate::currentDate();
    right->addWidget(new CalendarCard({today, today.addDays(-2), today.addDays(-5), today.addDays(-10)}, _rightBar));
    // 静态展示数据，后续可由页面传入实际内容。
    _leftBarLayout->addWidget(new CategoriesCard(categories, _leftBar));
    _leftBarLayout->addWidget(new SeriesCard({{"Media Embeds", 2}, {"Markdown Syntax Guide", 3}}, _leftBar));
    _leftBarLayout->addWidget(new TagsCard({"Astro", "Shirone", "Markdown", "教程", "日常", "摄影", "设计", "开源"}, _leftBar));
    _leftBarLayout->addStretch();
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
    _leftBarLayout->setSpacing(metrics.gap);
    _profileCard->setCompact(metrics.stacked);
    for (auto *card : _middleBar->findChildren<PostCard *>(QString(), Qt::FindDirectChildrenOnly))
        card->setCompact(metrics.compactPostCards);
    for (QWidget *column : {_middleBar, _rightBar})
        column->layout()->setSpacing(metrics.gap);
    _leftBar->setVisible(metrics.leftVisible);
    _rightBar->setVisible(metrics.rightVisible);
    // Below lg, Shirone places the primary sidebar after the main content.
    _parcelLayout->setDirection(metrics.stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    _parcelLayout->removeWidget(_leftBar);
    _parcelLayout->insertWidget(metrics.stacked ? 1 : 0, _leftBar);
    _leftBar->setSizePolicy(metrics.stacked ? QSizePolicy::Expanding : QSizePolicy::Fixed, QSizePolicy::Preferred);
    _leftBar->setMinimumWidth(metrics.stacked ? 0 : UiMetrics::SidebarWidth);
    _leftBar->setMaximumWidth(metrics.stacked ? QWIDGETSIZE_MAX : UiMetrics::SidebarWidth);
    _rightBar->setFixedWidth(UiMetrics::SidebarWidth);
}
