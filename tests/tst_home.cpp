//
// 首页数据接入的行为测试
//
// 覆盖三层：
//  1) JSON → 类型化数据的解析与 null 语义；
//  2) HomeController 的请求生命周期（乱序响应、切月、分页去重、失败重试）；
//  3) 控件 setter 的批量更新语义（不触发网络、不残留旧状态）。
//

#include <QApplication>
#include <QAbstractButton>
#include <QBoxLayout>
#include <QDate>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QSignalSpy>
#include <QSlider>
#include <QtTest>

#include "Core/Home/HomeApiClient.h"
#include "Core/Home/HomeController.h"
#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "index/ContentWidget.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"

namespace
{
// 只记录调用、不发起网络的测试替身。
class FakeHomeApi : public HomeApiClient
{
public:
    struct PostsCall
    {
        quint64 id = 0;
        Home::PostsQuery query;
    };

    QVector<quint64> homeCalls;
    QVector<PostsCall> postsCalls;
    QVector<quint64> calendarCalls;
    QStringList calendarMonths;
    QVector<quint64> cancelled;
    quint64 nextId = 1000;

    // 挂在 QApplication 上，控制器就不会接管所有权（测试里它是栈对象）。
    FakeHomeApi() { setParent(qApp); }

    RequestId fetchHome() override
    {
        const RequestId id = ++nextId;
        homeCalls.append(id);
        return id;
    }

    RequestId fetchPosts(const Home::PostsQuery &query) override
    {
        const RequestId id = ++nextId;
        postsCalls.append({id, query});
        return id;
    }

    RequestId fetchCalendar(const QString &month) override
    {
        const RequestId id = ++nextId;
        calendarCalls.append(id);
        calendarMonths.append(month);
        return id;
    }

    void cancel(RequestId id) override { cancelled.append(id); }
};

Home::PostSummary makePost(const QString &id, const QString &categoryId = QString())
{
    Home::PostSummary post;
    post.id = id;
    post.title = QStringLiteral("标题 %1").arg(id);
    post.description = QStringLiteral("摘要");
    post.publishedAt = QDateTime(QDate(2026, 8, 20), QTime(0, 0), QTimeZone::utc());
    post.category = {categoryId.isEmpty() ? QStringLiteral("category-guides") : categoryId, QStringLiteral("Guides"), 13};
    post.tags = {{QStringLiteral("tag-demo"), QStringLiteral("Demo"), 3}};
    post.wordCount = 100;
    post.coverUrl = QStringLiteral("/Images/Posts/%1/cover.webp").arg(id);
    return post;
}

Home::PageResult makePage(const QVector<Home::PostSummary> &items, int page, int total, bool hasMore,
                          const QString &categoryId = QString(), const QString &revision = QStringLiteral("rev-1"))
{
    Home::PageResult result;
    result.revision = revision;
    result.items = items;
    result.page = page;
    result.pageSize = 10;
    result.total = total;
    result.hasMore = hasMore;
    result.categoryId = categoryId;
    return result;
}

Home::HomeData makeHome(const QVector<Home::TaxonomyItem> &categories = {})
{
    Home::HomeData home;
    home.revision = QStringLiteral("rev-1");
    home.timezone = QStringLiteral("Asia/Shanghai");
    home.today = QDate(2026, 12, 9);
    home.homeText.title = QStringLiteral("Shirone");
    home.homeText.subtitles = {QStringLiteral("副标题")};
    home.profile = {QStringLiteral("Shirone"), QStringLiteral("bio"), QStringLiteral("/Images/Profile/avatar.webp")};
    home.announcement = {QStringLiteral("welcome"), QStringLiteral("公告"), QStringLiteral("文本"), true, true, false, {}, {}, false};
    home.hasAnnouncement = true;
    home.music.enabled = true;
    home.music.defaultTrackId = QStringLiteral("dazbee");
    home.music.tracks = {{QStringLiteral("dazbee"), QStringLiteral("曲目"), QStringLiteral("歌手"),
                          QStringLiteral("/Images/Music/dazbee.webp"), 241}};
    home.categories = categories;
    home.posts = makePage({makePost(QStringLiteral("guide"))}, 1, 20, true);
    home.posts.revision = home.revision; // 首页内嵌列表与首页同一快照
    home.stats.posts = 20;
    return home;
}

Home::CalendarData makeCalendar(const QString &month, const QString &revision = QStringLiteral("rev-1"))
{
    Home::CalendarData data;
    data.revision = revision;
    data.month = month;
    data.timezone = QStringLiteral("Asia/Shanghai");
    data.today = QDate(2026, 12, 9);
    data.days = {{QDate::fromString(month + QStringLiteral("-19"), Qt::ISODate), 1}};
    return data;
}

QAbstractButton *findButton(QWidget *root, const QString &text)
{
    const auto buttons = root->findChildren<QAbstractButton *>();
    for (QAbstractButton *button : buttons)
    {
        if (button->text() == text && !button->isHidden())
            return button;
    }
    return nullptr;
}

QAbstractButton *findButtonByAccessibleName(QWidget *root, const QString &name)
{
    const auto buttons = root->findChildren<QAbstractButton *>();
    for (QAbstractButton *button : buttons)
    {
        if (button->accessibleName() == name)
            return button;
    }
    return nullptr;
}

// 比较两帧在指定区域内的像素差异，用来确认“文字真的被画出来了”，而不只是设置了 text()。
bool regionDiffers(const QImage &left, const QImage &right, const QRect &region)
{
    const QRect rect = region.intersected(left.rect()).intersected(right.rect());
    int changed = 0;
    for (int y = rect.top(); y <= rect.bottom(); ++y)
        for (int x = rect.left(); x <= rect.right(); ++x)
            if (left.pixel(x, y) != right.pixel(x, y))
                ++changed;
    return changed > 10;
}
} // namespace

class TestHome : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qRegisterMetaType<Home::Channel>("Home::Channel");
        qRegisterMetaType<Home::HomeData>("Home::HomeData");
        qRegisterMetaType<Home::PageResult>("Home::PageResult");
        qRegisterMetaType<Home::CalendarData>("Home::CalendarData");
        qRegisterMetaType<QVector<Home::PostSummary>>("QVector<Home::PostSummary>");
    }

    // ── 1. 解析 ────────────────────────────────────────────
    void parsesHomeEnvelope();
    void parsesNullSemantics();
    void rejectsInvalidSchemaVersion();
    void parsesErrorBody();

    // ── 2. 控制器生命周期 ───────────────────────────────────
    void initialLoadRequestsHomeThenPostsAndCalendar();
    void stalePostsResponseIsIgnored();
    void lateHomeDoesNotResetNewerCategoryFilter();
    void filterChangeCancelsInFlightPostsRequest();
    void rapidMonthSwitchOnlyAppliesLatest();
    void duplicateIdsInPaginationAreDropped();
    void failedRefreshKeepsDataAndRetryRefetches();
    void refreshAndRevisionChangeRefetchFilteredPage();
    void paginationAcrossRevisionResyncsInsteadOfAppending();
    void retryRefetchesFailedPageNotLastSuccess();
    void parserRejectsIncompletePayload();
    void parseFailureKeepsControllerData();

    // ── 3. 控件 setter ─────────────────────────────────────
    void postCardReplacesDataAndKeepsCoverByIdentity();
    void categoryBarEmitsSelectionAndFallsBackToHome();
    void announcementDismissIsSessionScoped();
    void announcementActionLabelGetsUsableWidth();
    void cardButtonResizesForDynamicLabels();
    void calendarProgrammaticMonthDoesNotEmitChange();
    void musicCardWithoutTrackDisablesControls();
    void tagsCardKeepsFullListButShowsFooter();
    void calendarErrorRowOffersRetry();
    void statsCardReplacesRows();
    void contentWidgetAppliesBreakpointLayout();
    void homeLoadingStateDoesNotClaimEmpty();
    void calendarErrorInPageUsesLocalRetry();
    void musicRefreshPreservesLocalVolume();
    void contentWidgetDestroysWhileRequestsInFlight();

    // ── 4. 评论复审 R2 回归 ───────────────────────────────
    void mediaUrlsKeepVersionQuery();
    void homePageAdoptionClearsStalePostsError();
    void homePageAdoptionLeavesCalendarLoading();
};

// ── 解析 ────────────────────────────────────────────────────

void TestHome::parsesHomeEnvelope()
{
    const QByteArray body = R"({
        "schema_version": 1,
        "revision": "abc123",
        "data": {
            "timezone": "Asia/Shanghai",
            "today": "2026-12-09",
            "home_text": {"title": "Shirone", "subtitles": ["a", "b"]},
            "profile": {"name": "Shirone", "bio": "bio", "avatar_url": "/Images/Profile/avatar.webp"},
            "announcement": {"id": "welcome", "enabled": true, "title": "公告", "text": "hi",
                             "closable": true, "action": {"label": "GitHub", "url": "https://github.com", "external": true}},
            "music": {"enabled": true, "default_track_id": "dazbee", "default_volume": 0.7, "default_mode": "sequence",
                      "tracks": [{"id": "dazbee", "title": "曲目", "artist": "歌手", "duration_seconds": 241,
                                  "cover_url": "/Images/Music/dazbee.webp"}]},
            "categories": [{"id": "category-guides", "name": "Guides", "count": 13}],
            "tags": [{"id": "tag-demo", "name": "Demo", "count": 3}],
            "series": [{"id": "markdown-syntax-guide", "name": "Markdown Syntax Guide", "count": 3}],
            "stats": {"posts": 20, "moments": 6, "categories": 2, "tags": 27, "series": 2, "words": 5900,
                      "running_days": 1226, "last_activity": "2026-08-29T00:00:00+08:00"},
            "posts": {"items": [{"id": "guide", "title": "T", "published_at": "2026-08-26T00:00:00+08:00",
                                  "updated_at": null, "description": "D",
                                  "category": {"id": "category-guides", "name": "Guides"},
                                  "tags": [{"id": "tag-demo", "name": "Demo"}], "series_id": null,
                                  "word_count": 636, "pinned": true, "encrypted": false,
                                  "cover_url": "/Images/Posts/guide/cover.jpeg"}],
                       "page": 1, "page_size": 10, "total": 20, "has_more": true,
                       "filters": {"category_id": null, "tag_id": null, "series_id": null}}
        }
    })";

    Home::HomeData home;
    QString error;
    QVERIFY2(Home::parseHome(body, &home, &error), qPrintable(error));
    QCOMPARE(home.revision, QStringLiteral("abc123"));
    QCOMPARE(home.today, QDate(2026, 12, 9));
    QCOMPARE(home.homeText.subtitles.size(), 2);
    QCOMPARE(home.profile.avatarUrl, QStringLiteral("/Images/Profile/avatar.webp"));
    QVERIFY(home.hasAnnouncement);
    QVERIFY(home.announcement.hasAction);
    QCOMPARE(home.announcement.actionLabel, QStringLiteral("GitHub"));
    QVERIFY(home.announcement.actionExternal);
    QCOMPARE(home.music.tracks.size(), 1);
    QCOMPARE(home.music.tracks.first().durationSeconds, 241);
    QCOMPARE(home.categories.size(), 1);
    QCOMPARE(home.series.first().name, QStringLiteral("Markdown Syntax Guide"));
    QCOMPARE(home.stats.words, 5900);
    QCOMPARE(home.stats.runningDays, 1226);
    QCOMPARE(home.stats.lastActivity.date(), QDate(2026, 8, 29));
    QCOMPARE(home.posts.items.size(), 1);
    QCOMPARE(home.posts.items.first().wordCount, 636);
    QVERIFY(home.posts.items.first().pinned);
    QVERIFY(home.posts.hasMore);
    QVERIFY(home.hasCategory(QStringLiteral("category-guides")));
    QVERIFY(!home.hasCategory(QStringLiteral("category-missing")));
}

void TestHome::parsesNullSemantics()
{
    const QByteArray body = R"({
        "schema_version": 1, "revision": "r",
        "data": {
            "timezone": "Asia/Shanghai", "today": "2026-12-09",
            "home_text": {"title": "T", "subtitles": []},
            "profile": {"name": "N", "bio": "", "avatar_url": null},
            "announcement": {"id": "a", "enabled": false, "title": "", "text": "", "closable": true, "action": null},
            "music": {"enabled": false, "default_track_id": null, "default_volume": 0.5, "default_mode": "sequence", "tracks": []},
            "categories": [], "tags": [], "series": [],
            "stats": {"posts": 0, "moments": 0, "categories": 0, "tags": 0, "series": 0, "words": 0,
                      "running_days": 0, "last_activity": null},
            "posts": {"items": [{"id": "x", "title": "X", "published_at": "2026-08-20T00:00:00+08:00",
                                  "updated_at": null, "description": "D",
                                  "category": {"id": "category-guides", "name": "Guides"}, "tags": [],
                                  "series_id": null, "word_count": null, "pinned": false, "encrypted": true,
                                  "cover_url": null}],
                       "page": 1, "page_size": 10, "total": 1, "has_more": false,
                       "filters": {"category_id": null, "tag_id": null, "series_id": null}}
        }
    })";

    Home::HomeData home;
    QString error;
    QVERIFY2(Home::parseHome(body, &home, &error), qPrintable(error));
    QVERIFY(home.profile.avatarUrl.isEmpty());
    QVERIFY(home.music.defaultTrackId.isEmpty());
    QVERIFY(!home.stats.lastActivity.isValid());
    QCOMPARE(home.posts.items.first().wordCount, -1);
    QVERIFY(!home.posts.items.first().updatedAt.isValid());
    QVERIFY(home.posts.items.first().coverUrl.isEmpty());
    QVERIFY(home.posts.items.first().seriesId.isEmpty());
    QVERIFY(home.posts.items.first().encrypted);
    QVERIFY(!home.announcement.hasAction);
}

void TestHome::rejectsInvalidSchemaVersion()
{
    Home::HomeData home;
    QString error;
    QVERIFY(!Home::parseHome(R"({"schema_version": 2, "revision": "r", "data": {}})", &home, &error));
    QVERIFY(!error.isEmpty());
}

void TestHome::parsesErrorBody()
{
    QString code;
    QString message;
    QVERIFY(Home::parseError(R"({"error": {"code": "invalid_parameter", "message": "page 必须 >= 1", "field": "page"}})",
                             &code, &message));
    QCOMPARE(code, QStringLiteral("invalid_parameter"));
    QCOMPARE(message, QStringLiteral("page 必须 >= 1"));
}

// ── 控制器 ─────────────────────────────────────────────────

void TestHome::initialLoadRequestsHomeThenPostsAndCalendar()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy homeSpy(&controller, &HomeController::homeLoaded);
    QSignalSpy postsSpy(&controller, &HomeController::postsReplaced);
    QSignalSpy calendarSpy(&controller, &HomeController::calendarLoaded);
    QSignalSpy loadingSpy(&controller, &HomeController::loadingChanged);

    controller.start();
    QCOMPARE(api.homeCalls.size(), 1);
    QVERIFY(controller.isLoading(Home::Channel::Home));

    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(homeSpy.count(), 1);
    QCOMPARE(calendarSpy.count(), 0);
    QCOMPARE(api.calendarCalls.size(), 1);
    QCOMPARE(api.calendarMonths.last(), QStringLiteral("2026-12"));
    // 首页自带第 1 页列表，无筛选时直接应用，不再重复请求。
    QCOMPARE(postsSpy.count(), 1);
    QCOMPARE(api.postsCalls.size(), 0);
    QCOMPARE(controller.posts().items.size(), 1);
    QVERIFY(!controller.isLoading(Home::Channel::Home));

    emit api.calendarReady(api.calendarCalls.last(), makeCalendar(QStringLiteral("2026-12")));
    QCOMPARE(calendarSpy.count(), 1);
    QCOMPARE(controller.calendarMonth(), QDate(2026, 12, 1));
    QVERIFY(!controller.isLoading(Home::Channel::Calendar));
    QVERIFY(loadingSpy.count() >= 4);
}

void TestHome::stalePostsResponseIsIgnored()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy postsSpy(&controller, &HomeController::postsReplaced);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(postsSpy.count(), 1);

    controller.selectCategory(QStringLiteral("category-guides"));
    QCOMPARE(api.postsCalls.size(), 1);
    const quint64 staleId = api.postsCalls.first().id;

    controller.selectCategory(QStringLiteral("category-examples"));
    QCOMPARE(api.postsCalls.size(), 2);
    const quint64 freshId = api.postsCalls.last().id;

    emit api.postsReady(staleId, makePage({makePost(QStringLiteral("stale"))}, 1, 1, false, QStringLiteral("category-guides")));
    QCOMPARE(postsSpy.count(), 1); // 过期响应被丢弃

    emit api.postsReady(freshId, makePage({makePost(QStringLiteral("fresh"))}, 1, 1, false, QStringLiteral("category-examples")));
    QCOMPARE(postsSpy.count(), 2);
    QCOMPARE(controller.posts().items.first().id, QStringLiteral("fresh"));
}

void TestHome::lateHomeDoesNotResetNewerCategoryFilter()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy postsSpy(&controller, &HomeController::postsReplaced);
    const QVector<Home::TaxonomyItem> categories = {
        {QStringLiteral("category-guides"), QStringLiteral("Guides"), 13},
        {QStringLiteral("category-examples"), QStringLiteral("Examples"), 7},
    };
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome(categories));
    QCOMPARE(postsSpy.count(), 1);

    // 用户切到分类、又触发一次刷新；首页响应在筛选之后才回来
    controller.selectCategory(QStringLiteral("category-guides"));
    const quint64 filteredId = api.postsCalls.last().id;
    controller.refresh();
    const quint64 lateHomeId = api.homeCalls.last();
    controller.selectCategory(QStringLiteral("category-examples"));
    const quint64 freshId = api.postsCalls.last().id;
    QVERIFY(api.cancelled.contains(filteredId));

    emit api.homeReady(lateHomeId, makeHome(categories));
    // 晚到的首页响应既不套用无筛选列表，也不重置当前筛选
    QCOMPARE(postsSpy.count(), 1);
    QCOMPARE(controller.selectedCategoryId(), QStringLiteral("category-examples"));
    QCOMPARE(api.postsCalls.last().id, freshId);

    emit api.postsReady(freshId, makePage({makePost(QStringLiteral("examples"))}, 1, 7, false,
                                          QStringLiteral("category-examples")));
    QCOMPARE(postsSpy.count(), 2);
    QCOMPARE(controller.posts().items.first().id, QStringLiteral("examples"));
}

void TestHome::filterChangeCancelsInFlightPostsRequest()
{
    FakeHomeApi api;
    HomeController controller(&api);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    controller.selectCategory(QStringLiteral("category-guides"));
    const quint64 first = api.postsCalls.last().id;
    controller.selectCategory(QStringLiteral("category-examples"));
    QVERIFY(api.cancelled.contains(first));
}

void TestHome::rapidMonthSwitchOnlyAppliesLatest()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy calendarSpy(&controller, &HomeController::calendarLoaded);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    const quint64 firstId = api.calendarCalls.last();

    controller.selectMonth(QDate(2026, 3, 1));
    controller.selectMonth(QDate(2026, 4, 1));
    QCOMPARE(api.calendarMonths.last(), QStringLiteral("2026-04"));
    QVERIFY(api.cancelled.contains(firstId));

    emit api.calendarReady(firstId, makeCalendar(QStringLiteral("2026-12")));
    QCOMPARE(calendarSpy.count(), 0); // 旧月份结果被丢弃

    emit api.calendarReady(api.calendarCalls.last(), makeCalendar(QStringLiteral("2026-04")));
    QCOMPARE(calendarSpy.count(), 1);
    QCOMPARE(controller.calendarMonth(), QDate(2026, 4, 1));
}

void TestHome::duplicateIdsInPaginationAreDropped()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy appendSpy(&controller, &HomeController::postsAppended);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(controller.hasMore(), true);

    controller.loadMore();
    QCOMPARE(api.postsCalls.size(), 1);
    QCOMPARE(api.postsCalls.last().query.page, 2);

    // 服务端重复返回 guide（已在第 1 页出现过）
    emit api.postsReady(api.postsCalls.last().id,
                        makePage({makePost(QStringLiteral("guide")), makePost(QStringLiteral("second"))}, 2, 20, true));
    QCOMPARE(appendSpy.count(), 1);
    const auto items = appendSpy.first().at(0).value<QVector<Home::PostSummary>>();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items.first().id, QStringLiteral("second"));
}

void TestHome::failedRefreshKeepsDataAndRetryRefetches()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy errorSpy(&controller, &HomeController::errorChanged);
    QSignalSpy replaceSpy(&controller, &HomeController::postsReplaced);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(controller.posts().items.size(), 1);

    // 切换分类的请求失败：保留旧列表，只暴露错误
    controller.selectCategory(QStringLiteral("category-guides"));
    const quint64 failedId = api.postsCalls.last().id;
    QVERIFY(controller.isLoading(Home::Channel::Posts));
    emit api.requestFailed(failedId, Home::Channel::Posts, QStringLiteral("网络错误"));

    QCOMPARE(controller.error(Home::Channel::Posts), QStringLiteral("网络错误"));
    QCOMPARE(controller.posts().items.size(), 1); // 失败保留旧数据
    QCOMPARE(replaceSpy.count(), 1);              // 没有用空列表覆盖
    QVERIFY(!controller.isLoading(Home::Channel::Posts));
    QVERIFY(errorSpy.count() >= 1);

    controller.retry();
    QCOMPARE(api.postsCalls.size(), 2);
    QCOMPARE(api.postsCalls.last().query.page, 1);
    QCOMPARE(api.postsCalls.last().query.categoryId, QStringLiteral("category-guides"));
    QVERIFY(controller.error(Home::Channel::Posts).isEmpty());
}

// 跨版本分页：新快照的第 2 页不得拼接到旧列表，应触发一次同版本首页重取。
void TestHome::paginationAcrossRevisionResyncsInsteadOfAppending()
{
    FakeHomeApi api;
    HomeController controller(&api);
    QSignalSpy appendSpy(&controller, &HomeController::postsAppended);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(controller.posts().revision, QStringLiteral("rev-1"));
    QCOMPARE(controller.posts().items.size(), 1);

    controller.loadMore();
    const quint64 page2Id = api.postsCalls.last().id;
    emit api.postsReady(page2Id, makePage({makePost(QStringLiteral("second"))}, 2, 20, true,
                                          QString(), QStringLiteral("rev-2")));

    QCOMPARE(appendSpy.count(), 0);                 // 没有跨版本追加
    QCOMPARE(controller.posts().items.size(), 1);   // 旧数据保留到新结果可用
    QVERIFY(api.homeCalls.size() >= 2);             // 触发一次首页重取

    Home::HomeData rebuilt = makeHome();
    rebuilt.revision = QStringLiteral("rev-2");
    rebuilt.posts = makePage({makePost(QStringLiteral("p1b"))}, 1, 20, true, QString(),
                             QStringLiteral("rev-2"));
    emit api.homeReady(api.homeCalls.last(), rebuilt);
    QCOMPARE(controller.posts().revision, QStringLiteral("rev-2"));
    QCOMPARE(controller.posts().items.size(), 1);
    QCOMPARE(controller.posts().items.first().id, QStringLiteral("p1b"));
}

// 重试必须重放失败的那次请求（页号 + 筛选），不能退化成“最近成功的一页”。
void TestHome::retryRefetchesFailedPageNotLastSuccess()
{
    FakeHomeApi api;
    HomeController controller(&api);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    controller.loadMore();
    const quint64 page2Id = api.postsCalls.last().id;
    emit api.requestFailed(page2Id, Home::Channel::Posts, QStringLiteral("网络错误"));
    QCOMPARE(controller.error(Home::Channel::Posts), QStringLiteral("网络错误"));

    controller.retry(Home::Channel::Posts);
    QCOMPARE(api.postsCalls.size(), 2);
    QCOMPARE(api.postsCalls.last().query.page, 2);
    QVERIFY(api.postsCalls.last().query.categoryId.isEmpty());

    emit api.postsReady(api.postsCalls.last().id, makePage({makePost(QStringLiteral("second"))}, 2, 20, false));
    QCOMPARE(controller.posts().items.size(), 2); // 控制器累计列表与界面一致
    QCOMPARE(controller.posts().page, 2);
    QVERIFY(!controller.hasMore());
}

void TestHome::parserRejectsIncompletePayload()
{
    const auto validHome = [] {
        QJsonObject post{{QStringLiteral("id"), QStringLiteral("guide")},
                         {QStringLiteral("title"), QStringLiteral("T")},
                         {QStringLiteral("published_at"), QStringLiteral("2026-08-26T00:00:00+08:00")},
                         {QStringLiteral("updated_at"), QJsonValue()},
                         {QStringLiteral("description"), QStringLiteral("D")},
                         {QStringLiteral("category"), QJsonObject{{QStringLiteral("id"), QStringLiteral("category-guides")},
                                                                  {QStringLiteral("name"), QStringLiteral("Guides")}}},
                         {QStringLiteral("tags"), QJsonArray{}},
                         {QStringLiteral("series_id"), QJsonValue()},
                         {QStringLiteral("word_count"), 636},
                         {QStringLiteral("pinned"), true},
                         {QStringLiteral("encrypted"), false},
                         {QStringLiteral("cover_url"), QJsonValue()}};
        QJsonObject posts{{QStringLiteral("items"), QJsonArray{post}},
                          {QStringLiteral("page"), 1},
                          {QStringLiteral("page_size"), 10},
                          {QStringLiteral("total"), 1},
                          {QStringLiteral("has_more"), false},
                          {QStringLiteral("filters"), QJsonObject{{QStringLiteral("category_id"), QJsonValue()},
                                                                  {QStringLiteral("tag_id"), QJsonValue()},
                                                                  {QStringLiteral("series_id"), QJsonValue()}}}};
        return QJsonObject{
            {QStringLiteral("schema_version"), 1},
            {QStringLiteral("revision"), QStringLiteral("r1")},
            {QStringLiteral("data"),
             QJsonObject{{QStringLiteral("timezone"), QStringLiteral("Asia/Shanghai")},
                         {QStringLiteral("today"), QStringLiteral("2026-12-09")},
                         {QStringLiteral("home_text"), QJsonObject{{QStringLiteral("title"), QStringLiteral("T")},
                                                                   {QStringLiteral("subtitles"), QJsonArray{}}}},
                         {QStringLiteral("profile"), QJsonObject{{QStringLiteral("name"), QStringLiteral("N")},
                                                                 {QStringLiteral("bio"), QStringLiteral("")},
                                                                 {QStringLiteral("avatar_url"), QJsonValue()}}},
                         {QStringLiteral("announcement"), QJsonValue()},
                         {QStringLiteral("music"), QJsonObject{{QStringLiteral("enabled"), false},
                                                               {QStringLiteral("default_track_id"), QJsonValue()},
                                                               {QStringLiteral("default_volume"), 0.7},
                                                               {QStringLiteral("default_mode"), QStringLiteral("sequence")},
                                                               {QStringLiteral("tracks"), QJsonArray{}}}},
                         {QStringLiteral("categories"), QJsonArray{}},
                         {QStringLiteral("tags"), QJsonArray{}},
                         {QStringLiteral("series"), QJsonArray{}},
                         {QStringLiteral("stats"), QJsonObject{{QStringLiteral("posts"), 1},
                                                               {QStringLiteral("moments"), 0},
                                                               {QStringLiteral("categories"), 0},
                                                               {QStringLiteral("tags"), 0},
                                                               {QStringLiteral("series"), 0},
                                                               {QStringLiteral("words"), 0},
                                                               {QStringLiteral("running_days"), 0},
                                                               {QStringLiteral("last_activity"), QJsonValue()}}},
                         {QStringLiteral("posts"), posts}}},
        };
    };

    const auto parseWith = [](const QJsonObject &envelope, QString *error) {
        Home::HomeData home;
        return Home::parseHome(QJsonDocument(envelope).toJson(QJsonDocument::Compact), &home, error);
    };

    QString error;
    QVERIFY2(parseWith(validHome(), &error), qPrintable(error)); // 基准载荷合法

    QString code;
    QString message;
    QJsonObject broken = validHome();
    QJsonObject data = broken.value(QStringLiteral("data")).toObject();
    data.remove(QStringLiteral("posts"));
    broken[QStringLiteral("data")] = data;
    QVERIFY(!parseWith(broken, &error)); // 缺少 posts
    QVERIFY(!error.isEmpty());

    broken = validHome();
    data = broken.value(QStringLiteral("data")).toObject();
    QJsonObject posts = data.value(QStringLiteral("posts")).toObject();
    posts[QStringLiteral("items")] = QStringLiteral("oops"); // 类型错误
    data[QStringLiteral("posts")] = posts;
    broken[QStringLiteral("data")] = data;
    QVERIFY(!parseWith(broken, &error));

    broken = validHome();
    data = broken.value(QStringLiteral("data")).toObject();
    posts = data.value(QStringLiteral("posts")).toObject();
    QJsonArray items = posts.value(QStringLiteral("items")).toArray();
    QJsonObject post = items.first().toObject();
    post.remove(QStringLiteral("id")); // 不完整文章
    items.replace(0, post);
    posts[QStringLiteral("items")] = items;
    data[QStringLiteral("posts")] = posts;
    broken[QStringLiteral("data")] = data;
    QVERIFY(!parseWith(broken, &error));

    broken = validHome();
    data = broken.value(QStringLiteral("data")).toObject();
    QJsonObject stats = data.value(QStringLiteral("stats")).toObject();
    stats[QStringLiteral("words")] = -3; // 非法计数
    data[QStringLiteral("stats")] = stats;
    broken[QStringLiteral("data")] = data;
    QVERIFY(!parseWith(broken, &error));

    // 错误体解析
    QVERIFY(Home::parseError(R"({"error": {"code": "invalid_parameter", "message": "bad"}})", &code, &message));
    QCOMPARE(code, QStringLiteral("invalid_parameter"));
}

void TestHome::parseFailureKeepsControllerData()
{
    FakeHomeApi api;
    HomeController controller(&api);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(controller.posts().items.size(), 1);

    // 解析失败在客户端边界被拦截，只会以 requestFailed 形式到达控制器：旧数据必须保留
    Home::HomeData invalid;
    QString error;
    QVERIFY(!Home::parseHome(R"({"schema_version": 1, "revision": "r", "data": {"posts": {}}})", &invalid, &error));

    controller.refresh(); // 触发一次真实在途的首页请求
    emit api.requestFailed(api.homeCalls.last(), Home::Channel::Home, error);

    QVERIFY(!controller.home().revision.isEmpty());
    QCOMPARE(controller.posts().items.size(), 1);
    QCOMPARE(controller.error(Home::Channel::Home), error);
}

// ── 控件 setter ────────────────────────────────────────────
void TestHome::refreshAndRevisionChangeRefetchFilteredPage()
{
    FakeHomeApi api;
    HomeController controller(&api);
    Home::TaxonomyItem category;
    category.id = QStringLiteral("category-guides");
    category.name = QStringLiteral("Guides");
    category.count = 3;

    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome({category}));
    QCOMPARE(api.postsCalls.size(), 0); // 首页自带第 1 页

    controller.selectCategory(QStringLiteral("category-guides"));
    QCOMPARE(api.postsCalls.size(), 1);
    emit api.postsReady(api.postsCalls.last().id,
                        makePage({makePost(QStringLiteral("p1"), QStringLiteral("category-guides"))}, 1, 3, true,
                                 QStringLiteral("category-guides")));

    // 刷新：有筛选时首页响应不会覆盖列表，必须单独重取当前筛选的第 1 页
    controller.refresh();
    QCOMPARE(api.postsCalls.size(), 2);
    QCOMPARE(api.postsCalls.last().query.page, 1);
    QCOMPARE(api.postsCalls.last().query.categoryId, QStringLiteral("category-guides"));
    emit api.postsReady(api.postsCalls.last().id,
                        makePage({makePost(QStringLiteral("p1"), QStringLiteral("category-guides"))}, 1, 3, true,
                                 QStringLiteral("category-guides")));

    // 修订号变化：内容集已重建，当前筛选同样要重新取第 1 页
    Home::HomeData rebuilt = makeHome({category});
    rebuilt.revision = QStringLiteral("rev-2");
    emit api.homeReady(api.homeCalls.last(), rebuilt);
    QCOMPARE(api.postsCalls.size(), 3);
    QCOMPARE(api.postsCalls.last().query.page, 1);
    QCOMPARE(api.postsCalls.last().query.categoryId, QStringLiteral("category-guides"));
}

void TestHome::postCardReplacesDataAndKeepsCoverByIdentity()
{
    PostCardData first;
    first.id = QStringLiteral("guide");
    first.title = QStringLiteral("Guide");
    first.hasCover = true;
    first.coverUrl = QUrl(QStringLiteral("http://localhost:8000/Images/Posts/guide/cover.jpeg"));
    PostCard card(first);

    QPixmap cover(8, 8);
    cover.fill(Qt::red);
    card.setCover(cover);

    // 同一篇文章刷新：封面保留
    card.setData(first);
    QCOMPARE(card.data().id, QStringLiteral("guide"));
    QVERIFY(card.data().hasCover);

    // 换一篇文章且没有封面：旧封面必须被清掉
    PostCardData second;
    second.id = QStringLiteral("other");
    second.title = QStringLiteral("Other");
    card.setData(second);
    QCOMPARE(card.data().id, QStringLiteral("other"));
    QVERIFY(!card.data().hasCover);
    QVERIFY(card.data().coverUrl.isEmpty());

    card.clearCover();
    QVERIFY(!card.data().hasCover);
}

void TestHome::categoryBarEmitsSelectionAndFallsBackToHome()
{
    CategoryBar bar;
    QSignalSpy selected(&bar, &CategoryBar::categorySelected);
    QSignalSpy homeRequested(&bar, &CategoryBar::homeRequested);
    bar.setCategories({{QStringLiteral("category-guides"), QStringLiteral("Guides"), 13},
                       {QStringLiteral("category-examples"), QStringLiteral("Examples"), 7}});

    QAbstractButton *guides = findButton(&bar, QStringLiteral("Guides"));
    QVERIFY(guides);
    guides->click();
    QCOMPARE(selected.count(), 1);
    QCOMPARE(selected.first().at(0).toString(), QStringLiteral("category-guides"));
    QCOMPARE(bar.selectedCategoryId(), QStringLiteral("category-guides"));

    bar.setSelectedCategory(QStringLiteral("category-examples"));
    QCOMPARE(bar.selectedCategoryId(), QStringLiteral("category-examples"));

    QAbstractButton *home = findButton(&bar, QStringLiteral("首页"));
    QVERIFY(home);
    home->click();
    QCOMPARE(homeRequested.count(), 1);
    QVERIFY(bar.selectedCategoryId().isEmpty());

    // 分类被删除后回到首页态
    bar.setSelectedCategory(QStringLiteral("category-guides"));
    bar.setCategories({{QStringLiteral("category-examples"), QStringLiteral("Examples"), 7}});
    QVERIFY(bar.selectedCategoryId().isEmpty());
}

void TestHome::announcementDismissIsSessionScoped()
{
    AnnouncementCard card;
    QSignalSpy dismissSpy(&card, &AnnouncementCard::dismissRequested);
    AnnouncementData data;
    data.id = QStringLiteral("welcome");
    data.title = QStringLiteral("公告");
    data.text = QStringLiteral("hi");
    data.enabled = true;
    data.closable = true;
    card.setAnnouncement(data);
    QVERIFY(card.isVisibleTo(&card) || !card.isHidden());

    QAbstractButton *close = findButtonByAccessibleName(&card, QStringLiteral("关闭公告"));
    QVERIFY(close);
    close->click();
    QCOMPARE(dismissSpy.count(), 1);
    QCOMPARE(dismissSpy.first().at(0).toString(), QStringLiteral("welcome"));
    QVERIFY(card.isHidden());

    // 同一条公告再次下发：保持隐藏
    card.setAnnouncement(data);
    QVERIFY(card.isHidden());

    // 新公告：重新显示
    AnnouncementData next = data;
    next.id = QStringLiteral("second");
    card.setAnnouncement(next);
    QVERIFY(!card.isHidden());
}

void TestHome::calendarProgrammaticMonthDoesNotEmitChange()
{
    CalendarCard card;
    QSignalSpy monthSpy(&card, &CalendarCard::monthChanged);
    card.setToday(QDate(2026, 12, 9));
    card.setMonth(QDate(2026, 12, 1));
    card.setDays({QDate(2026, 12, 19)});
    QCOMPARE(monthSpy.count(), 0);
    QCOMPARE(card.month(), QDate(2026, 12, 1));

    QAbstractButton *next = findButtonByAccessibleName(&card, QStringLiteral("下个月"));
    QVERIFY(next);
    next->click();
    QCOMPARE(monthSpy.count(), 1);
    QCOMPARE(monthSpy.first().at(0).toInt(), 2027);
    QCOMPARE(monthSpy.first().at(1).toInt(), 1);
    QCOMPARE(card.month(), QDate(2027, 1, 1));
}

void TestHome::musicCardWithoutTrackDisablesControls()
{
    MusicPlayerCard card;
    card.setTrack(MusicTrack{});
    QVERIFY(card.track().title.isEmpty());

    QSlider *progress = nullptr;
    QSlider *volume = nullptr;
    for (QSlider *slider : card.findChildren<QSlider *>())
    {
        if (slider->accessibleName() == QStringLiteral("播放进度"))
            progress = slider;
        else if (slider->accessibleName() == QStringLiteral("音量"))
            volume = slider;
    }
    QVERIFY(progress);
    QVERIFY(volume);
    QVERIFY(!progress->isEnabled());
    QVERIFY(!volume->isEnabled());

    card.setTrack({QStringLiteral("曲目"), QStringLiteral("歌手"), 241});
    QCOMPARE(card.track().durationSeconds, 241);
    QVERIFY(progress->isEnabled());
    QVERIFY(volume->isEnabled());
    QCOMPARE(progress->maximum(), 241);

    // 未知时长：进度不可拖动，但音量仍然可用
    card.setTrack({QStringLiteral("未知时长"), QStringLiteral("歌手"), -1});
    QVERIFY(!progress->isEnabled());
    QVERIFY(volume->isEnabled());
}

void TestHome::tagsCardKeepsFullListButShowsFooter()
{
    TagsCard card({});
    const QList<TagItem> tags = {
        {QStringLiteral("tag-a"), QStringLiteral("a")}, {QStringLiteral("tag-b"), QStringLiteral("b")},
        {QStringLiteral("tag-c"), QStringLiteral("c")}, {QStringLiteral("tag-d"), QStringLiteral("d")},
        {QStringLiteral("tag-e"), QStringLiteral("e")}, {QStringLiteral("tag-f"), QStringLiteral("f")},
        {QStringLiteral("tag-g"), QStringLiteral("g")}, {QStringLiteral("tag-h"), QStringLiteral("h")},
    };
    QSignalSpy activated(&card, &TagsCard::tagActivated);
    QSignalSpy viewAll(&card, &TagsCard::viewAllRequested);
    card.setTags(tags);
    QCOMPARE(card.tags().size(), 8);
    QVERIFY(findButton(&card, QStringLiteral("查看全部标签")) != nullptr);

    // 点击标签必须上报稳定 ID，而不是显示名
    QAbstractButton *chip = findButton(&card, QStringLiteral("a"));
    QVERIFY(chip);
    chip->click();
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.first().at(0).toString(), QStringLiteral("tag-a"));

    QAbstractButton *footer = findButton(&card, QStringLiteral("查看全部标签"));
    QVERIFY(footer);
    footer->click();
    QCOMPARE(viewAll.count(), 1);

    card.setTags({{QStringLiteral("tag-a"), QStringLiteral("a")}});
    QCOMPARE(card.tags().size(), 1);
    QVERIFY(findButton(&card, QStringLiteral("查看全部标签")) == nullptr);
}

void TestHome::calendarErrorRowOffersRetry()
{
    CalendarCard card;
    QSignalSpy retrySpy(&card, &CalendarCard::retryRequested);
    card.setToday(QDate(2026, 12, 9));
    card.setMonth(QDate(2026, 12, 1));
    QVERIFY(!card.hasError());

    card.setError(QStringLiteral("日历加载失败"));
    QVERIFY(card.hasError());
    QAbstractButton *retry = findButton(&card, QStringLiteral("重试"));
    QVERIFY(retry);
    retry->click();
    QCOMPARE(retrySpy.count(), 1);

    card.clearError();
    QVERIFY(!card.hasError());
    QVERIFY(findButton(&card, QStringLiteral("重试")) == nullptr);
}

void TestHome::homeLoadingStateDoesNotClaimEmpty()
{
    auto *api = new FakeHomeApi;
    ContentWidget widget(api, nullptr);
    widget.start();
    auto *status = widget.findChild<QLabel *>(QStringLiteral("statusLabel"));
    QVERIFY(status);
    QCOMPARE(status->text(), QStringLiteral("正在加载文章…")); // 首次加载不能显示“暂无文章”

    Home::HomeData empty = makeHome();
    empty.posts = makePage({}, 1, 0, false);
    empty.posts.revision = empty.revision;
    emit api->homeReady(api->homeCalls.last(), empty);
    QCOMPARE(status->text(), QStringLiteral("暂无文章"));
}

void TestHome::calendarErrorInPageUsesLocalRetry()
{
    auto *api = new FakeHomeApi;
    ContentWidget widget(api, nullptr);
    widget.start();
    emit api->homeReady(api->homeCalls.last(), makeHome());
    const quint64 calendarId = api->calendarCalls.last();

    emit api->requestFailed(calendarId, Home::Channel::Calendar, QStringLiteral("日历加载失败"));
    auto *calendar = widget.findChild<QWidget *>(QStringLiteral("calendarCard"));
    QVERIFY(calendar);
    QVERIFY(!calendar->isHidden());
    QAbstractButton *retry = findButton(calendar, QStringLiteral("重试"));
    QVERIFY(retry);

    retry->click();
    QCOMPARE(api->calendarCalls.size(), 2); // 只重试日历频道
    QCOMPARE(api->calendarMonths.last(), QStringLiteral("2026-12"));

    emit api->calendarReady(api->calendarCalls.last(), makeCalendar(QStringLiteral("2026-12")));
    auto *calendarCard = widget.findChild<CalendarCard *>();
    QVERIFY(calendarCard);
    QVERIFY(!calendarCard->hasError());
}

void TestHome::musicRefreshPreservesLocalVolume()
{
    auto *api = new FakeHomeApi;
    ContentWidget widget(api, nullptr);
    widget.start();
    emit api->homeReady(api->homeCalls.last(), makeHome());

    auto *music = widget.findChild<QWidget *>(QStringLiteral("musicCard"));
    QVERIFY(music);
    QSlider *volume = nullptr;
    for (QSlider *slider : music->findChildren<QSlider *>())
    {
        if (slider->accessibleName() == QStringLiteral("音量"))
            volume = slider;
    }
    QVERIFY(volume);
    QCOMPARE(volume->value(), 70);

    volume->setValue(30); // 用户本地调节，刷新不应被重置
    Home::HomeData refreshed = makeHome();
    refreshed.homeText.title = QStringLiteral("Shirone 2");
    emit api->homeReady(api->homeCalls.last(), refreshed);
    QCOMPARE(volume->value(), 30);
}

void TestHome::contentWidgetDestroysWhileRequestsInFlight()
{
    FakeHomeApi api; // 构造函数已挂到 qApp，不进控制器所有权，便于析构后观察取消记录
    {
        ContentWidget widget(&api, nullptr);
        widget.start();
        QCOMPARE(api.homeCalls.size(), 1);
    }
    // 页面析构时应先取消在途请求，再销毁控制器/客户端
    QVERIFY(!api.cancelled.isEmpty());
    QVERIFY(api.cancelled.contains(api.homeCalls.first()));
}

void TestHome::statsCardReplacesRows()
{
    SiteStatsCard card({});
    QVERIFY(card.items().isEmpty());
    const QList<SiteStatsItem> items = {
        {QStringLiteral("文章"), QStringLiteral("20"), SiteStatsItem::Icon::Article},
        {QStringLiteral("瞬间"), QStringLiteral("6"), SiteStatsItem::Icon::Forum},
        {QStringLiteral("分类"), QStringLiteral("2"), SiteStatsItem::Icon::Folder},
    };
    card.setItems(items);
    QCOMPARE(card.items().size(), 3);
    card.setItems({items.first()});
    QCOMPARE(card.items().size(), 1);
}

// 断点行为：applyLayout 只调整布局，不触发任何请求
void TestHome::contentWidgetAppliesBreakpointLayout()
{
    ContentWidget widget(nullptr);
    auto *left = widget.findChild<QWidget *>(QStringLiteral("leftColumn"));
    auto *right = widget.findChild<QWidget *>(QStringLiteral("rightColumn"));
    auto *middle = widget.findChild<QWidget *>(QStringLiteral("middleColumn"));
    QVERIFY(left && right && middle);

    auto *parcelLayout = qobject_cast<QBoxLayout *>(left->parentWidget()->layout());
    QVERIFY(parcelLayout);

    // 桌面宽屏：左右栏都在，横向排列
    widget.applyLayout(ResponsiveLayout::forWidth(1600));
    QVERIFY(!left->isHidden());
    QVERIFY(!right->isHidden());
    QCOMPARE(parcelLayout->direction(), QBoxLayout::LeftToRight);

    // 平板：右栏收起，仍然是横向
    widget.applyLayout(ResponsiveLayout::forWidth(1100));
    QVERIFY(!left->isHidden());
    QVERIFY(right->isHidden());
    QCOMPARE(parcelLayout->direction(), QBoxLayout::LeftToRight);

    // 窄屏：单列堆叠，左栏排到中间栏之后
    widget.applyLayout(ResponsiveLayout::forWidth(900));
    QCOMPARE(parcelLayout->direction(), QBoxLayout::TopToBottom);
    QCOMPARE(parcelLayout->indexOf(left), 1);
    QVERIFY(left->minimumWidth() == 0);

    // 手机宽度：卡片切换为紧凑布局（卡片由数据驱动，这里手工挂一张验证 applyLayout 的批量下发）
    auto *postContainer = widget.findChild<QWidget *>(QStringLiteral("postContainer"));
    QVERIFY(postContainer);
    auto *card = new PostCard(PostCardData{}, postContainer);
    postContainer->layout()->addWidget(card);

    widget.applyLayout(ResponsiveLayout::forWidth(375));
    QVERIFY(card->isCompact());

    widget.applyLayout(ResponsiveLayout::forWidth(1440));
    QVERIFY(!card->isCompact());
}

// ── 评论复审 R2 回归 ────────────────────────────────────────

// R2-1：TonalText 按钮在换文案后必须按新文字重算宽度，并且文字真的被绘制出来。
void TestHome::cardButtonResizesForDynamicLabels()
{
    CardButton button(SvgIcon::Kind::Update, QString(), CardButton::Style::TonalText, 32, nullptr);
    QCOMPARE(button.minimumHeight(), 32);
    QCOMPARE(button.maximumHeight(), 32);
    const int iconOnlyWidth = button.width();
    const QImage iconOnly = button.grab().toImage();

    button.setLabel(QStringLiteral("GitHub"));
    QVERIFY(button.width() > iconOnlyWidth);
    QVERIFY(button.width() >= button.fontMetrics().horizontalAdvance(QStringLiteral("GitHub")) + 44);
    const QImage github = button.grab().toImage();
    QVERIFY2(regionDiffers(iconOnly, github, QRect(12, 4, button.width() - 40, button.height() - 8)),
             "GitHub 文案没有绘制出来");

    button.setLabel(QStringLiteral("查看全部系列的更长的按钮文案"));
    const int longWidth = button.width();
    QVERIFY(longWidth > github.width());
    const QImage longImage = button.grab().toImage();
    QVERIFY(regionDiffers(github, longImage,
                          QRect(12, 4, qMin(github.width(), longWidth) - 40, github.height() - 8)));

    button.setLabel(QStringLiteral("重试"));
    QCOMPARE(button.height(), 32);
    QVERIFY(button.width() < longWidth);
    QVERIFY(button.width() >= button.fontMetrics().horizontalAdvance(QStringLiteral("重试")) + 44);
    const QImage shortImage = button.grab().toImage();
    QVERIFY(regionDiffers(longImage, shortImage,
                          QRect(12, 4, qMin(shortImage.width(), longWidth) - 40, shortImage.height() - 8)));
}

// 公告动作按钮由 setAnnouncement 后才拿到文案，必须仍能完整显示。
void TestHome::announcementActionLabelGetsUsableWidth()
{
    AnnouncementCard card;
    AnnouncementData data;
    data.id = QStringLiteral("welcome");
    data.title = QStringLiteral("公告");
    data.text = QStringLiteral("正文");
    data.enabled = true;
    data.closable = true;
    data.actionLabel = QStringLiteral("GitHub");
    data.actionUrl = QStringLiteral("https://github.com");
    card.setAnnouncement(data);

    QAbstractButton *action = findButtonByAccessibleName(&card, QStringLiteral("GitHub"));
    QVERIFY(action);
    QVERIFY(!action->isHidden());
    QVERIFY(action->width() >= action->fontMetrics().horizontalAdvance(QStringLiteral("GitHub")) + 44);
    card.resize(280, card.sizeHint().height());
    card.show();
    QCoreApplication::processEvents();
    QCOMPARE(action->height(), 32);

    // 文案再次变化（长/短）时宽度同步，避免沿用旧尺寸裁剪。
    const int githubWidth = action->width();
    data.actionLabel = QStringLiteral("在 GitHub 上查看完整项目");
    card.setAnnouncement(data);
    action = findButtonByAccessibleName(&card, data.actionLabel);
    QVERIFY(action);
    QVERIFY(action->width() > githubWidth);
    data.actionLabel = QStringLiteral("重试");
    card.setAnnouncement(data);
    action = findButtonByAccessibleName(&card, data.actionLabel);
    QVERIFY(action);
    QVERIFY(action->width() >= action->fontMetrics().horizontalAdvance(data.actionLabel) + 44);
}

// R2-2 数据层：版本参数属于媒体地址的一部分，解析不能丢掉。
void TestHome::mediaUrlsKeepVersionQuery()
{
    const QByteArray body = R"({
        "schema_version": 1, "revision": "rev-v",
        "data": {
            "timezone": "Asia/Shanghai", "today": "2026-12-09",
            "home_text": {"title": "T", "subtitles": []},
            "profile": {"name": "N", "bio": "", "avatar_url": "/Images/Profile/avatar.webp?v=1a2b3c4d"},
            "music": {"enabled": true, "default_track_id": "t", "default_volume": 0.5,
                      "default_mode": "sequence",
                      "tracks": [{"id": "t", "title": "T", "artist": "A", "duration_seconds": 10,
                                  "cover_url": "/Images/Music/t.webp?v=deadbeef"}]},
            "categories": [], "tags": [], "series": [],
            "stats": {"posts": 1, "moments": 0, "categories": 0, "tags": 0, "series": 0, "words": 1,
                      "running_days": 1, "last_activity": null},
            "posts": {"items": [{"id": "p", "title": "P", "published_at": "2026-08-20T00:00:00+08:00",
                                  "updated_at": null, "description": "D",
                                  "category": {"id": "category-c", "name": "C"}, "tags": [],
                                  "series_id": null, "word_count": 1, "pinned": false,
                                  "encrypted": false,
                                  "cover_url": "/Images/Posts/p/cover.webp?v=0badc0de"}],
                      "page": 1, "page_size": 10, "total": 1, "has_more": false,
                      "filters": {"category_id": null, "tag_id": null, "series_id": null}}
        }
    })";
    Home::HomeData home;
    QString error;
    QVERIFY2(Home::parseHome(body, &home, &error), qPrintable(error));
    QCOMPARE(home.profile.avatarUrl, QStringLiteral("/Images/Profile/avatar.webp?v=1a2b3c4d"));
    QCOMPARE(home.music.tracks.first().coverUrl, QStringLiteral("/Images/Music/t.webp?v=deadbeef"));
    QCOMPARE(home.posts.items.first().coverUrl, QStringLiteral("/Images/Posts/p/cover.webp?v=0badc0de"));
}

// R2-3：首页刷新成功并采用自带第 1 页后，旧分页错误必须清除，分页继续从第 1 页之后开始。
void TestHome::homePageAdoptionClearsStalePostsError()
{
    FakeHomeApi api;
    HomeController controller(&api);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QCOMPARE(controller.posts().items.size(), 1);

    controller.loadMore();
    QCOMPARE(api.postsCalls.last().query.page, 2);
    emit api.requestFailed(api.postsCalls.last().id, Home::Channel::Posts, QStringLiteral("分页失败"));
    QVERIFY(!controller.error(Home::Channel::Posts).isEmpty());

    controller.refresh();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QVERIFY2(controller.error(Home::Channel::Posts).isEmpty(),
             "首页第 1 页已成为当前列表，旧分页错误应清除");
    QCOMPARE(controller.posts().items.size(), 1);
    QVERIFY(controller.hasMore());

    controller.loadMore();
    QCOMPARE(api.postsCalls.last().query.page, 2);
    emit api.postsReady(api.postsCalls.last().id, makePage({makePost(QStringLiteral("second"))}, 2, 20, false));
    QCOMPARE(controller.posts().items.size(), 2);
}

// R2-3 反面：首页采用第 1 页只清理文章频道自身状态，不能影响其他频道的加载状态。
// 说明：月历频道在首页刷新时会主动重新请求，其错误由新请求清除，因此这里断言的是
// 文章频道的错误清理不会波及月历频道的“加载中”状态。
void TestHome::homePageAdoptionLeavesCalendarLoading()
{
    FakeHomeApi api;
    HomeController controller(&api);
    controller.start();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    emit api.requestFailed(api.calendarCalls.last(), Home::Channel::Calendar, QStringLiteral("日历失败"));
    QVERIFY(!controller.error(Home::Channel::Calendar).isEmpty());

    controller.refresh();
    emit api.homeReady(api.homeCalls.last(), makeHome());
    QVERIFY(controller.error(Home::Channel::Posts).isEmpty());
    // 首页采用自带页后月历重新加载，仍应处于加载中而不是被文章频道的清理逻辑打断。
    QVERIFY(controller.isLoading(Home::Channel::Calendar));
}

QTEST_MAIN(TestHome)
#include "tst_home.moc"
