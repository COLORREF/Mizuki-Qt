//
// Created by TX on 2026/6/23.
//

#ifndef MIZUKI_QT_CONTENTWIDGET_H
#define MIZUKI_QT_CONTENTWIDGET_H

#include <QWidget>
#include <QHash>
#include <QUrl>

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"

class QVBoxLayout;
class QHBoxLayout;
class QLabel;
class QWidget;
class ProfileCard;
class MusicPlayerCard;
class AnnouncementCard;
class CategoriesCard;
class SeriesCard;
class TagsCard;
class SiteStatsCard;
class CalendarCard;
class CategoryBar;
class PostCard;
class CardButton;
class HomeApiClient;
class HomeController;

// 首页视图：只负责把页面控制器给出的数据放进控件，并把用户操作转成控制器调用。
// 网络请求一律由 HomeApiClient/HomeController 发起，控件自身不访问网络。
class ContentWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ContentWidget(QWidget *parent = nullptr);
    // 允许外部传入 API 客户端（测试替身或复用客户端）；无父对象时由控制器接管所有权。
    ContentWidget(HomeApiClient *api, QWidget *parent);
    ~ContentWidget() override;
    void applyLayout(const ResponsiveLayout::Metrics &metrics) const;
    void start();
    // 供页面级刷新入口复用：请求由控制器发起，控件只转发意图。
    void refresh();

signals:
    void homeTextChanged(const QString &title, const QStringList &subtitles);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi();
    void connectInteractions();

    // 媒体与 API 同源：按客户端的基地址解析，便于自定义服务器与测试环境。
    QUrl resolveMediaUrl(const QString &path) const;

    void applyHome(const Home::HomeData &data);
    void replacePosts(const Home::PageResult &page);
    void appendPosts(const QVector<Home::PostSummary> &items, bool hasMore, int total);
    void applyCalendar(const Home::CalendarData &calendar);
    void setChannelLoading(Home::Channel channel, bool loading);
    void setChannelError(Home::Channel channel, const QString &message);

    void updateProfile(const Home::HomeData &data);
    void updateMusic(const Home::Music &music);
    void updateAnnouncement(const Home::Announcement &announcement);
    void updateDirectory(const Home::HomeData &data);
    void updateStats(const Home::Stats &stats);
    void updateCategoryBar(const Home::HomeData &data);

    // 图片资源按“期望地址 / 已加载地址”区分身份，失败后下次数据刷新可重试，
    // 迟到响应由请求号与地址共同校验，避免旧图回调串到新数据上。
    void applyAvatarUrl(const QString &avatarUrl);
    void applyMusicCover(const QString &coverUrl);
    void cancelImageRequests();

    void rebuildPostCards(const QVector<Home::PostSummary> &items, bool append);
    PostCard *createPostCard(const Home::PostSummary &post);
    void requestCover(PostCard *card, const QUrl &url);
    void cancelCoverRequests();
    void updatePostStatus();

    QHBoxLayout *_contentLayout;
    QWidget *_parcel;
    QHBoxLayout *_parcelLayout;
    QWidget *_leftBar;
    QWidget *_middleBar;
    QWidget *_rightBar;

    QVBoxLayout *_leftBarLayout;
    ProfileCard *_profileCard;
    MusicPlayerCard *_musicCard;
    AnnouncementCard *_announcementCard;
    CategoriesCard *_categoriesCard;
    SeriesCard *_seriesCard;
    TagsCard *_tagsCard;

    CategoryBar *_categoryBar;
    CardButton *_refreshButton;
    QWidget *_statusBar;
    QLabel *_statusLabel;
    CardButton *_retryButton;
    QWidget *_postContainer;
    QVBoxLayout *_postLayout;
    CardButton *_loadMoreButton;

    SiteStatsCard *_statsCard;
    CalendarCard *_calendarCard;

    HomeApiClient *_api;
    HomeController *_controller;

    QHash<PostCard *, quint64> _coverRequests;
    quint64 _avatarRequest = 0;
    quint64 _musicCoverRequest = 0;
    QString _avatarDesiredUrl;
    QString _avatarLoadedUrl;
    QString _musicCoverDesiredUrl;
    QString _musicCoverLoadedUrl;
    Home::MusicTrack _musicTrack;
    int _musicVolumePercent = -1;

    QString _homeError;
    QString _postsError;
    QString _calendarError;
    bool _homeLoaded = false;
    bool _homeLoading = false;
    bool _postsLoading = false;
    bool _calendarLoading = false;
    bool _hasMore = false;
};

#endif //MIZUKI_QT_CONTENTWIDGET_H
