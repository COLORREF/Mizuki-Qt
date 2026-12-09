//
// Created by TX on 2026/6/23.
//

#ifndef MIZUKI_QT_CONTENTWIDGET_H
#define MIZUKI_QT_CONTENTWIDGET_H

#include <QUrl>
#include <QWidget>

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

// 首页视图：展示已加载的数据，直接处理分类选择和文章分页。
// 构造时接收已加载的完整配置，图片请求和更新由各卡片自行处理。
class ContentWidget : public QWidget
{
    Q_OBJECT

  public:
    explicit ContentWidget(const Home::HomeData &data, QWidget *parent = nullptr);
    void applyLayout(const ResponsiveLayout::Metrics &metrics) const;

  protected:
    void paintEvent(QPaintEvent *event) override;

  private:
    void buildUi();
    void connectInteractions();

    void applyHome(const Home::HomeData &data);
    void selectCategory(const QString &id);
    void showPosts(bool append = false);

    void updateAnnouncement(const Home::Announcement &announcement);
    void updateDirectory(const Home::HomeData &data);
    void updateStats(const Home::Stats &stats);
    void updateCategoryBar(const Home::HomeData &data);

    void rebuildPostCards(const QVector<Home::PostSummary> &items, bool append);
    PostCard *createPostCard(const Home::PostSummary &post);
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
    QWidget *_statusBar;
    QLabel *_statusLabel;
    QWidget *_postContainer;
    QVBoxLayout *_postLayout;
    CardButton *_loadMoreButton;

    SiteStatsCard *_statsCard;
    CalendarCard *_calendarCard;

    QVector<Home::PostSummary> _posts;
    QString _selectedCategoryId;
    int _visiblePostCount = 0;
    static constexpr int PageSize = 10;

    bool _hasMore = false;
};

#endif // MIZUKI_QT_CONTENTWIDGET_H
