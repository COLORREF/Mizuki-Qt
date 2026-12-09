//
// Created by TX on 2026/6/23.
//

#include "ContentWidget.h"
#include "Core/Home/HomeApiClient.h"
#include "Core/Home/HomeController.h"
#include "Core/ResourceManager/ResourceManager.h"
#include "Core/ResourcePath.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/UiFont.h"
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include "Widgets/SeriesCard/SeriesCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"

#include <memory>

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPointer>
#include <QVBoxLayout>

#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/UiMetrics.h"
#include "Core/Theme/ThemeModeController.h"

namespace
{
QString displayDate(const QDateTime &value)
{
    return value.isValid() ? value.date().toString(QStringLiteral("yyyy-MM-dd")) : QString();
}

QString lastActivityText(const QDateTime &value)
{
    const QString date = displayDate(value);
    return date.isEmpty() ? QStringLiteral("—") : date;
}

// 只比较会影响播放器展示的元数据；封面地址单独走图片通道。
bool sameMusicTrack(const Home::MusicTrack &left, const Home::MusicTrack &right)
{
    return left.id == right.id && left.title == right.title && left.artist == right.artist
           && left.durationSeconds == right.durationSeconds;
}
} // namespace

ContentWidget::ContentWidget(QWidget *parent) :
    ContentWidget(new HomeApiClient(), parent)
{
}

ContentWidget::ContentWidget(HomeApiClient *api, QWidget *parent) :
    QWidget(parent),
    _contentLayout(new QHBoxLayout(this)),
    _parcel(new QWidget(this)),
    _parcelLayout(new QHBoxLayout(_parcel)),
    _leftBar(new QWidget(_parcel)),
    _middleBar(new QWidget(_parcel)),
    _rightBar(new QWidget(_parcel)),
    _leftBarLayout(new QVBoxLayout(_leftBar)),
    _profileCard(new ProfileCard(_leftBar)),
    _musicCard(new MusicPlayerCard(_leftBar)),
    _announcementCard(new AnnouncementCard(_leftBar)),
    _categoriesCard(new CategoriesCard({}, _leftBar)),
    _seriesCard(new SeriesCard({}, _leftBar)),
    _tagsCard(new TagsCard({}, _leftBar)),
    _categoryBar(new CategoryBar(_middleBar)),
    _refreshButton(nullptr),
    _statusBar(nullptr),
    _statusLabel(nullptr),
    _retryButton(nullptr),
    _postContainer(nullptr),
    _postLayout(nullptr),
    _loadMoreButton(nullptr),
    _statsCard(new SiteStatsCard({}, _rightBar)),
    _calendarCard(new CalendarCard(_rightBar)),
    // api 无父对象时由 HomeController 接管所有权，保证析构时先取消请求再销毁客户端。
    _api(api != nullptr ? api : new HomeApiClient()),
    _controller(new HomeController(_api, this))
{
    buildUi();
    connectInteractions();
}

ContentWidget::~ContentWidget()
{
    // 显式取消，避免销毁期间仍有图片回调排队；ResourceManager 也会按上下文销毁兜底。
    cancelImageRequests();
}

void ContentWidget::start()
{
    _controller->start();
}

void ContentWidget::refresh()
{
    _controller->refresh();
}

void ContentWidget::buildUi()
{
    // 三栏命名供断点测试/调试定位
    _leftBar->setObjectName(QStringLiteral("leftColumn"));
    _middleBar->setObjectName(QStringLiteral("middleColumn"));
    _rightBar->setObjectName(QStringLiteral("rightColumn"));
    _profileCard->setObjectName(QStringLiteral("profileCard"));
    _musicCard->setObjectName(QStringLiteral("musicCard"));
    _announcementCard->setObjectName(QStringLiteral("announcementCard"));
    _categoriesCard->setObjectName(QStringLiteral("categoriesCard"));
    _seriesCard->setObjectName(QStringLiteral("seriesCard"));
    _tagsCard->setObjectName(QStringLiteral("tagsCard"));
    _statsCard->setObjectName(QStringLiteral("statsCard"));
    _calendarCard->setObjectName(QStringLiteral("calendarCard"));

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
    _leftBarLayout->addWidget(_musicCard);
    _leftBarLayout->addWidget(_announcementCard);
    _leftBarLayout->addWidget(_categoriesCard);
    _leftBarLayout->addWidget(_seriesCard);
    _leftBarLayout->addWidget(_tagsCard);
    _leftBarLayout->addStretch();

    auto *middle = new QVBoxLayout(_middleBar);
    middle->setContentsMargins(0, 0, 0, 0);
    middle->setSpacing(UiMetrics::Gap);

    // 分类栏右侧保留一个常驻刷新入口；窄屏下按钮收起为图标宽度。
    auto *barRow = new QWidget(_middleBar);
    auto *barRowLayout = new QHBoxLayout(barRow);
    barRowLayout->setContentsMargins(0, 0, 0, 0);
    barRowLayout->setSpacing(8);
    barRowLayout->addWidget(_categoryBar, 1);
    _refreshButton = new CardButton(SvgIcon::Kind::Update, QString(), CardButton::Style::TonalText, 32, barRow);
    _refreshButton->setToolTip(QStringLiteral("刷新首页数据"));
    _refreshButton->setAccessibleName(QStringLiteral("刷新首页"));
    barRowLayout->addWidget(_refreshButton, 0, Qt::AlignVCenter);
    middle->addWidget(barRow);

    // 加载/失败/空态共用一条轻量状态行，数据到达后自动隐藏。
    _statusBar = new QWidget(_middleBar);
    auto *statusLayout = new QHBoxLayout(_statusBar);
    statusLayout->setContentsMargins(4, 0, 4, 0);
    statusLayout->setSpacing(8);
    _statusLabel = new QLabel(_statusBar);
    _statusLabel->setObjectName(QStringLiteral("statusLabel"));
    _statusLabel->setFont(UiFont::make(14));
    QPalette statusPalette = _statusLabel->palette();
    statusPalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
    _statusLabel->setPalette(statusPalette);
    _retryButton = new CardButton(SvgIcon::Kind::Update, QStringLiteral("重试"), CardButton::Style::TonalText, 32, _statusBar);
    statusLayout->addWidget(_statusLabel);
    statusLayout->addStretch();
    statusLayout->addWidget(_retryButton);
    _statusBar->setVisible(false);
    middle->addWidget(_statusBar);

    _postContainer = new QWidget(_middleBar);
    _postContainer->setObjectName(QStringLiteral("postContainer"));
    _postLayout = new QVBoxLayout(_postContainer);
    _postLayout->setContentsMargins(0, 0, 0, 0);
    _postLayout->setSpacing(UiMetrics::Gap);
    _loadMoreButton = new CardButton(SvgIcon::Kind::Chevron, QStringLiteral("加载更多"), CardButton::Style::TonalText, 32, _postContainer);
    _loadMoreButton->setVisible(false);
    _postLayout->addWidget(_loadMoreButton, 0, Qt::AlignHCenter);
    _postLayout->addStretch();
    middle->addWidget(_postContainer);
    middle->addStretch();

    auto *right = new QVBoxLayout(_rightBar);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(UiMetrics::Gap);
    right->addWidget(_statsCard);
    right->addWidget(_calendarCard);
    right->addStretch();
    // 首次数据到达前不显示空壳卡片。
    _statsCard->setVisible(false);
    _calendarCard->setVisible(false);

    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ContentWidget::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this, QOverload<>::of(&ContentWidget::update));
    connect(&Palette::instance(), &Palette::appColorChange, _statusLabel, [this] {
        QPalette palette = _statusLabel->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        _statusLabel->setPalette(palette);
    });
}

QUrl ContentWidget::resolveMediaUrl(const QString &path) const
{
    return _api->baseUrl().resolved(QUrl(path));
}

void ContentWidget::connectInteractions()
{
    connect(_categoryBar, &CategoryBar::categorySelected, this, [this](const QString &categoryId) {
        _controller->selectCategory(categoryId);
    });
    connect(_categoryBar, &CategoryBar::homeRequested, this, [this] {
        _controller->selectCategory(QString());
    });
    connect(_categoryBar, &CategoryBar::archiveRequested, this, [] {
        qInfo() << "归档页尚未实现，暂不跳转";
    });
    connect(_categoriesCard, &CategoriesCard::itemActivated, this, [this](const QString &categoryId) {
        _controller->selectCategory(categoryId);
    });
    connect(_categoriesCard, &CategoriesCard::viewAllRequested, this, [] {
        qInfo() << "分类总览页尚未实现，暂不跳转";
    });
    connect(_seriesCard, &CategoriesCard::itemActivated, this, [](const QString &seriesId) {
        // 系列筛选页不在本阶段范围内，先只记录意图，避免发出会被拒绝的请求。
        qInfo() << "系列筛选尚未实现:" << seriesId;
    });
    connect(_seriesCard, &CategoriesCard::viewAllRequested, this, [] {
        qInfo() << "系列总览页尚未实现，暂不跳转";
    });
    connect(_tagsCard, &TagsCard::tagActivated, this, [](const QString &tagId) {
        // 标签筛选页不在本阶段范围内；上传稳定 id，不按显示名反查。
        qInfo() << "标签筛选尚未实现:" << tagId;
    });
    connect(_tagsCard, &TagsCard::viewAllRequested, this, [] {
        qInfo() << "标签总览页尚未实现，暂不跳转";
    });
    connect(_refreshButton, &QAbstractButton::clicked, this, [this] {
        _controller->refresh();
    });
    connect(_loadMoreButton, &QAbstractButton::clicked, this, [this] {
        _controller->loadMore();
    });
    connect(_retryButton, &QAbstractButton::clicked, this, [this] {
        // 状态行只承载首页/列表错误，按具体通道重试，不做全局猜测。
        if (!_homeError.isEmpty())
            _controller->retry(Home::Channel::Home);
        else
            _controller->retry(Home::Channel::Posts);
    });
    connect(_calendarCard, &CalendarCard::monthChanged, this, [this](int year, int month) {
        _controller->selectMonth(QDate(year, month, 1));
    });
    connect(_calendarCard, &CalendarCard::retryRequested, this, [this] {
        _controller->retry(Home::Channel::Calendar);
    });
    connect(_announcementCard, &AnnouncementCard::dismissRequested, this, [](const QString &announcementId) {
        qInfo() << "公告已在本次会话中关闭:" << announcementId;
    });
    connect(_announcementCard, &AnnouncementCard::actionRequested, this, [](const QString &announcementId) {
        qInfo() << "公告动作目标不在本阶段范围:" << announcementId;
    });

    connect(_controller, &HomeController::homeLoaded, this, &ContentWidget::applyHome);
    connect(_controller, &HomeController::postsReplaced, this, &ContentWidget::replacePosts);
    connect(_controller, &HomeController::postsAppended, this, &ContentWidget::appendPosts);
    connect(_controller, &HomeController::calendarLoaded, this, &ContentWidget::applyCalendar);
    connect(_controller, &HomeController::loadingChanged, this, &ContentWidget::setChannelLoading);
    connect(_controller, &HomeController::errorChanged, this, &ContentWidget::setChannelError);
}

void ContentWidget::applyHome(const Home::HomeData &data)
{
    _homeLoaded = true;
    _homeError.clear();
    updateProfile(data);
    updateAnnouncement(data.announcement);
    updateMusic(data.music);
    updateCategoryBar(data);
    updateDirectory(data);
    updateStats(data.stats);
    _categoryBar->setSelectedCategory(_controller->selectedCategoryId());
    if (data.today.isValid())
        _calendarCard->setToday(data.today);
    updatePostStatus();
    emit homeTextChanged(data.homeText.title, data.homeText.subtitles);
}

void ContentWidget::updateProfile(const Home::HomeData &data)
{
    _profileCard->setProfile(data.profile.name, data.profile.bio);
    applyAvatarUrl(data.profile.avatarUrl);
}

void ContentWidget::applyAvatarUrl(const QString &avatarUrl)
{
    // 已加载或正在下载同一地址时不重复请求；空地址表示服务端撤下头像，立即清空。
    if (_avatarDesiredUrl == avatarUrl && (_avatarLoadedUrl == avatarUrl || _avatarRequest != 0))
        return;
    _avatarDesiredUrl = avatarUrl;
    if (_avatarRequest != 0)
    {
        ResourceManager::manager().cancelImage(_avatarRequest);
        _avatarRequest = 0;
    }
    if (avatarUrl.isEmpty())
    {
        _avatarLoadedUrl.clear();
        _profileCard->setAvatar(QPixmap());
        return;
    }

    _avatarRequest = ResourceManager::manager().requestImage(resolveMediaUrl(avatarUrl), this,
        [this, avatarUrl](const ResourceManager::ImageResult &result) {
            _avatarRequest = 0;
            if (_avatarDesiredUrl != avatarUrl)
                return; // 迟到的旧地址响应
            if (!result.error.isEmpty())
            {
                // 保留上一次成功头像；下次数据刷新会重试该地址。
                _avatarLoadedUrl.clear();
                return;
            }
            _avatarLoadedUrl = avatarUrl;
            _profileCard->setAvatar(result.pixmap);
        });
}

void ContentWidget::updateMusic(const Home::Music &music)
{
    // 未启用的音乐模块整块隐藏，而不是留下一个永远不可用的播放器外壳。
    _musicCard->setVisible(music.enabled);
    if (!music.enabled)
    {
        if (_musicCoverRequest != 0)
        {
            ResourceManager::manager().cancelImage(_musicCoverRequest);
            _musicCoverRequest = 0;
        }
        _musicCoverDesiredUrl.clear();
        _musicCoverLoadedUrl.clear();
        _musicTrack = Home::MusicTrack();
        _musicVolumePercent = -1;
        _musicCard->setTrack(MusicTrack{});
        _musicCard->clearCover();
        return;
    }

    const Home::MusicTrack *selected = nullptr;
    for (const Home::MusicTrack &candidate : music.tracks)
    {
        if (candidate.id == music.defaultTrackId)
        {
            selected = &candidate;
            break;
        }
    }
    if (!selected && !music.tracks.isEmpty())
        selected = &music.tracks.constFirst();
    const Home::MusicTrack current = selected ? *selected : Home::MusicTrack();

    // 元数据未变化时不要重新 setTrack，否则刷新会重置本地播放进度与播放状态。
    if (!sameMusicTrack(current, _musicTrack))
    {
        _musicTrack = current;
        _musicCard->setTrack({current.title, current.artist, current.durationSeconds});
    }

    // 服务端默认音量只在配置变化时应用，避免覆盖用户本地调节。
    const int volume = qBound(0, qRound(music.defaultVolume * 100.0), 100);
    if (volume != _musicVolumePercent)
    {
        _musicVolumePercent = volume;
        _musicCard->setVolumePercent(volume);
    }

    applyMusicCover(current.coverUrl);
}

void ContentWidget::applyMusicCover(const QString &coverUrl)
{
    if (_musicCoverDesiredUrl == coverUrl && (_musicCoverLoadedUrl == coverUrl || _musicCoverRequest != 0))
        return;
    _musicCoverDesiredUrl = coverUrl;
    if (_musicCoverRequest != 0)
    {
        ResourceManager::manager().cancelImage(_musicCoverRequest);
        _musicCoverRequest = 0;
    }
    if (coverUrl.isEmpty())
    {
        _musicCoverLoadedUrl.clear();
        _musicCard->clearCover();
        return;
    }

    // 换图先清旧封面，避免旧图与新曲目信息串位。
    _musicCoverLoadedUrl.clear();
    _musicCard->clearCover();
    _musicCoverRequest = ResourceManager::manager().requestImage(resolveMediaUrl(coverUrl), this,
        [this, coverUrl](const ResourceManager::ImageResult &result) {
            _musicCoverRequest = 0;
            if (_musicCoverDesiredUrl != coverUrl)
                return;
            if (!result.error.isEmpty())
                return; // 保持占位，下次刷新重试
            _musicCoverLoadedUrl = coverUrl;
            _musicCard->setCover(result.pixmap);
        });
}

void ContentWidget::updateAnnouncement(const Home::Announcement &announcement)
{
    AnnouncementData data;
    data.id = announcement.id;
    data.title = announcement.title;
    data.text = announcement.text;
    data.closable = announcement.closable;
    data.enabled = announcement.enabled;
    if (announcement.hasAction)
    {
        data.actionLabel = announcement.actionLabel;
        data.actionUrl = announcement.actionUrl;
    }
    _announcementCard->setAnnouncement(data);
}

void ContentWidget::updateCategoryBar(const Home::HomeData &data)
{
    QList<CategoryItem> categories;
    categories.reserve(data.categories.size());
    for (const Home::TaxonomyItem &category : data.categories)
        categories.append({category.id, category.name, category.count});
    _categoryBar->setCategories(categories);
}

void ContentWidget::updateDirectory(const Home::HomeData &data)
{
    QList<CategoryItem> categories;
    categories.reserve(data.categories.size());
    for (const Home::TaxonomyItem &category : data.categories)
        categories.append({category.id, category.name, category.count});
    _categoriesCard->setItems(categories);

    QList<CategoryItem> series;
    series.reserve(data.series.size());
    for (const Home::TaxonomyItem &item : data.series)
        series.append({item.id, item.name, item.count});
    _seriesCard->setItems(series);

    // 标签保留稳定 id 供后续筛选使用，显示名只用于展示。
    QList<TagItem> tags;
    tags.reserve(data.tags.size());
    for (const Home::TaxonomyItem &tag : data.tags)
        tags.append({tag.id, tag.name});
    _tagsCard->setTags(tags);
    _tagsCard->setVisible(!tags.isEmpty());
}

void ContentWidget::updateStats(const Home::Stats &stats)
{
    using Icon = SiteStatsItem::Icon;
    const QList<SiteStatsItem> items = {
        {QStringLiteral("文章"), QString::number(stats.posts), Icon::Article},
        {QStringLiteral("瞬间"), QString::number(stats.moments), Icon::Forum},
        {QStringLiteral("分类"), QString::number(stats.categories), Icon::Folder},
        {QStringLiteral("标签"), QString::number(stats.tags), Icon::Tag},
        {QStringLiteral("系列"), QString::number(stats.series), Icon::Stories},
        {QStringLiteral("总字数"), QLocale().toString(stats.words), Icon::Edit},
        {QStringLiteral("运行天数"), QString::number(stats.runningDays), Icon::CalendarMonth},
        {QStringLiteral("最近更新"), lastActivityText(stats.lastActivity), Icon::Update},
    };
    _statsCard->setItems(items);
    _statsCard->setVisible(true);
}

void ContentWidget::replacePosts(const Home::PageResult &page)
{
    _hasMore = page.hasMore;
    rebuildPostCards(page.items, false);
    _categoryBar->setSelectedCategory(_controller->selectedCategoryId());
    updatePostStatus();
}

void ContentWidget::appendPosts(const QVector<Home::PostSummary> &items, bool hasMore, int total)
{
    Q_UNUSED(total);
    _hasMore = hasMore;
    rebuildPostCards(items, true);
    updatePostStatus();
}

void ContentWidget::rebuildPostCards(const QVector<Home::PostSummary> &items, bool append)
{
    if (!append)
    {
        cancelCoverRequests();
        // 只保留「加载更多」按钮和末尾伸缩项。
        while (_postLayout->count() > 2)
        {
            QLayoutItem *item = _postLayout->takeAt(0);
            if (QWidget *widget = item->widget())
            {
                widget->hide();
                widget->deleteLater();
            }
            delete item;
        }
    }
    int insertIndex = _postLayout->indexOf(_loadMoreButton);
    if (insertIndex < 0)
        insertIndex = 0;
    for (const Home::PostSummary &post : items)
    {
        PostCard *card = createPostCard(post);
        _postLayout->insertWidget(insertIndex++, card);
    }
}

PostCard *ContentWidget::createPostCard(const Home::PostSummary &post)
{
    PostCardData data;
    data.id = post.id;
    data.title = post.title;
    data.date = displayDate(post.publishedAt);
    data.category = post.category.name;
    data.wordCount = post.wordCount >= 0 ? QStringLiteral("%1 字").arg(QLocale().toString(post.wordCount)) : QString();
    data.description = post.description;
    for (const Home::TaxonomyItem &tag : post.tags)
        data.tags.append(tag.name);
    data.pinned = post.pinned;
    data.encrypted = post.encrypted;
    data.hasCover = !post.coverUrl.isEmpty();
    data.coverUrl = data.hasCover ? resolveMediaUrl(post.coverUrl) : QUrl();

    auto *card = new PostCard(data, _postContainer);
    card->setCompact(SizeManager::manager()->metrics().compactPostCards);
    if (data.hasCover)
        requestCover(card, data.coverUrl);
    return card;
}

void ContentWidget::requestCover(PostCard *card, const QUrl &url)
{
    // 记录每张卡片当前的请求号，回调时用它丢弃被替换或被取消的结果。
    auto token = std::make_shared<quint64>(0);
    QPointer<PostCard> guard(card);
    const quint64 requestId = ResourceManager::manager().requestImage(url, this,
        [this, guard, token](const ResourceManager::ImageResult &result) {
            if (!guard || _coverRequests.value(guard) != *token)
                return;
            _coverRequests.remove(guard);
            if (result.error.isEmpty())
                guard->setCover(result.pixmap);
        });
    *token = requestId;
    if (requestId != 0)
        _coverRequests.insert(card, requestId);
}

void ContentWidget::cancelCoverRequests()
{
    for (auto it = _coverRequests.cbegin(); it != _coverRequests.cend(); ++it)
        ResourceManager::manager().cancelImage(it.value());
    _coverRequests.clear();
}

void ContentWidget::cancelImageRequests()
{
    cancelCoverRequests();
    if (_avatarRequest != 0)
    {
        ResourceManager::manager().cancelImage(_avatarRequest);
        _avatarRequest = 0;
    }
    if (_musicCoverRequest != 0)
    {
        ResourceManager::manager().cancelImage(_musicCoverRequest);
        _musicCoverRequest = 0;
    }
}

void ContentWidget::updatePostStatus()
{
    const int cardCount = _postLayout->count() - 2;
    QString message;
    bool retryVisible = false;
    if (!_homeError.isEmpty())
    {
        message = _homeError;
        retryVisible = true;
    }
    else if (!_postsError.isEmpty())
    {
        message = _postsError;
        retryVisible = true;
    }
    else if ((_homeLoading || _postsLoading) && cardCount <= 0)
    {
        message = QStringLiteral("正在加载文章…");
    }
    else if (_homeLoaded && cardCount <= 0)
    {
        message = QStringLiteral("暂无文章");
    }

    _statusLabel->setText(message);
    _retryButton->setVisible(retryVisible);
    _statusBar->setVisible(!message.isEmpty());
    _loadMoreButton->setVisible(_hasMore && _postsError.isEmpty());
    _loadMoreButton->setEnabled(!_postsLoading);
    _loadMoreButton->setLabel(_postsLoading ? QStringLiteral("加载中…") : QStringLiteral("加载更多"));
}

void ContentWidget::setChannelLoading(Home::Channel channel, bool loading)
{
    switch (channel)
    {
    case Home::Channel::Home:
        _homeLoading = loading;
        break;
    case Home::Channel::Posts:
        _postsLoading = loading;
        break;
    case Home::Channel::Calendar:
        _calendarLoading = loading;
        if (loading)
            _calendarCard->clearError(); // 重试进行中先收起旧错误
        break;
    }
    updatePostStatus();
}

void ContentWidget::setChannelError(Home::Channel channel, const QString &message)
{
    switch (channel)
    {
    case Home::Channel::Home:
        _homeError = message;
        break;
    case Home::Channel::Posts:
        _postsError = message;
        break;
    case Home::Channel::Calendar:
        _calendarError = message;
        if (message.isEmpty())
        {
            _calendarCard->clearError();
        }
        else
        {
            // 日历失败在卡片内部就地提示并重试，不影响首页/列表数据。
            _calendarCard->setError(message);
            _calendarCard->setVisible(true);
        }
        break;
    }
    updatePostStatus();
}

void ContentWidget::applyCalendar(const Home::CalendarData &calendar)
{
    if (calendar.today.isValid())
        _calendarCard->setToday(calendar.today);
    _calendarCard->setMonth(calendar.monthDate());
    QSet<QDate> dates;
    for (const Home::CalendarDay &day : calendar.days)
    {
        if (day.date.isValid())
            dates.insert(day.date);
    }
    _calendarCard->setPostDates(dates);
    _calendarCard->clearError();
    _calendarCard->setVisible(true);
}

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
    for (auto *card : _postContainer->findChildren<PostCard *>(QString(), Qt::FindDirectChildrenOnly))
        card->setCompact(metrics.compactPostCards);
    for (QWidget *column : {_middleBar, _rightBar})
        column->layout()->setSpacing(metrics.gap);
    _postLayout->setSpacing(metrics.gap);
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
