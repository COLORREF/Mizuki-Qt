//
// 首页页面控制器
//
// 负责页面级编排：首次加载、分类筛选、分页、日历切月、刷新与重试。
// 每个频道维护自增请求 id 与加载/错误状态，过期响应按 id 丢弃；
// 失败时保留已有数据，只更新错误状态。
// 内容版本（revision）贯穿首页/列表/日历：跨版本的分页响应直接丢弃并触发重新同步，
// 避免“新目录 + 旧列表”长期混用。
//

#ifndef MIZUKI_QT_HOMECONTROLLER_H
#define MIZUKI_QT_HOMECONTROLLER_H

#include <QDate>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>

#include "HomeApiClient.h"
#include "HomeTypes.h"

class HomeController : public QObject
{
    Q_OBJECT

public:
    // api 若没有父对象则归控制器所有，控制器析构时先取消请求再随子对象一起销毁
    explicit HomeController(HomeApiClient *api, QObject *parent = nullptr);
    ~HomeController() override;

    void start();
    void refresh();
    void retry();
    void retry(Home::Channel channel);

    void selectCategory(const QString &categoryId);
    void loadMore();
    void selectMonth(const QDate &month);

    const Home::HomeData &home() const { return _home; }
    const Home::PageResult &posts() const { return _posts; }
    const Home::CalendarData &calendar() const { return _calendar; }
    QString selectedCategoryId() const { return _selectedCategoryId; }
    QDate calendarMonth() const { return _calendarMonth; }
    bool hasMore() const { return _hasMore; }
    int total() const { return _total; }
    bool isLoading(Home::Channel channel) const;
    QString error(Home::Channel channel) const;

signals:
    void homeLoaded(const Home::HomeData &data);
    void postsReplaced(const Home::PageResult &page);
    void postsAppended(const QVector<Home::PostSummary> &items, bool hasMore, int total);
    void calendarLoaded(const Home::CalendarData &data);
    void loadingChanged(Home::Channel channel, bool loading);
    void errorChanged(Home::Channel channel, const QString &message);

private:
    static constexpr int kPageSize = 10;

    struct PostsRequest
    {
        quint64 id = 0;
        Home::PostsQuery query;
        bool replace = true;
    };

    void loadHome();
    void loadPosts(int page, bool replace);
    void issuePosts(const Home::PostsQuery &query, bool replace);
    void loadCalendar(const QDate &month);
    void applyPage(const Home::PageResult &page, bool replace);
    void resetPostsState();
    void cancelAll();
    void resync();
    void setLoading(Home::Channel channel, bool loading);
    void setError(Home::Channel channel, const QString &message);
    QDate defaultMonth() const;

    void handleHomeReady(quint64 id, const Home::HomeData &data);
    void handlePostsReady(quint64 id, const Home::PageResult &page);
    void handleCalendarReady(quint64 id, const Home::CalendarData &calendar);
    void handleFailed(quint64 id, Home::Channel channel, const QString &message);

    QPointer<HomeApiClient> _api;
    Home::HomeData _home;
    QString _revision;
    Home::PageResult _posts;
    Home::CalendarData _calendar;

    QString _selectedCategoryId;
    QDate _calendarMonth;
    QSet<QString> _shownIds;
    int _loadedPage = 0;
    bool _hasMore = false;
    int _total = 0;
    bool _started = false;
    bool _resyncing = false;

    quint64 _homeRequest = 0;
    PostsRequest _activePosts;
    quint64 _calendarRequest = 0;
    bool _homeLoading = false;
    bool _postsLoading = false;
    bool _calendarLoading = false;
    QString _homeError;
    QString _postsError;
    QString _calendarError;

    // 失败请求的原始参数：重试必须重发失败的那一页/那个筛选，而不是“最近成功的一页”
    Home::PostsQuery _failedPosts;
    bool _failedPostsReplace = true;
    bool _hasFailedPosts = false;
    QDate _failedCalendarMonth;
};

#endif //MIZUKI_QT_HOMECONTROLLER_H
