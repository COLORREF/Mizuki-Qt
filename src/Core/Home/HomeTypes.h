//
// 首页数据值类型与 JSON 解析边界
//
// 后端 JSON 只在这里被翻译成 Qt 类型：控件拿到的是结构化数据，
// 不再接触 QJsonObject。null 语义用哨兵表达（-1 表示无字数，无效 QDateTime 表示无时间），
// 调用方无需层层判空。
//

#ifndef MIZUKI_QT_HOMETYPES_H
#define MIZUKI_QT_HOMETYPES_H

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Home
{
    // 请求频道：控制器按频道维护 generation 与加载状态
    enum class Channel
    {
        Home,
        Posts,
        Calendar,
    };

    struct TaxonomyItem
    {
        QString id;
        QString name;
        int count = 0;
    };

    struct PostSummary
    {
        QString id;
        QString title;
        QString description;
        QDateTime publishedAt;
        QDateTime updatedAt; // 无效表示 null
        TaxonomyItem category;
        QVector<TaxonomyItem> tags;
        QString seriesId;
        int wordCount = -1; // -1 表示 null（加密或未统计）
        bool pinned = false;
        bool encrypted = false;
        QString coverUrl; // 空表示无封面
    };

    struct PostsQuery
    {
        int page = 1;
        int pageSize = 10;
        QString categoryId;
        QString tagId;
        QString seriesId;

        bool hasFilter() const
        {
            return !categoryId.isEmpty() || !tagId.isEmpty() || !seriesId.isEmpty();
        }

        QString toQueryString() const;
    };

    struct PageResult
    {
        QString revision; // 响应所属内容版本，跨版本的分页不得拼接到一起
        QVector<PostSummary> items;
        int page = 1;
        int pageSize = 10;
        int total = 0;
        bool hasMore = false;
        QString categoryId;
        QString tagId;
        QString seriesId;
    };

    struct Stats
    {
        int posts = 0;
        int moments = 0;
        int categories = 0;
        int tags = 0;
        int series = 0;
        int words = 0;
        int runningDays = 0;
        QDateTime lastActivity; // 无效表示 null
    };

    struct HomeText
    {
        QString title;
        QStringList subtitles;
    };

    struct Profile
    {
        QString name;
        QString bio;
        QString avatarUrl;
    };

    struct Announcement
    {
        QString id;
        QString title;
        QString text;
        bool enabled = false;
        bool closable = true;
        bool hasAction = false;
        QString actionLabel;
        QString actionUrl;
        bool actionExternal = false;
    };

    struct MusicTrack
    {
        QString id;
        QString title;
        QString artist;
        QString coverUrl;
        int durationSeconds = -1; // -1 表示未知时长
    };

    struct Music
    {
        bool enabled = false;
        QString defaultTrackId;
        double defaultVolume = 0.7;
        QString defaultMode = QStringLiteral("sequence"); // 合约当前只定义 sequence
        QVector<MusicTrack> tracks;
    };

    struct CalendarDay
    {
        QDate date;
        int count = 0;
    };

    struct CalendarData
    {
        QString revision; // 响应所属内容版本
        QString month;    // YYYY-MM
        QString timezone;
        QDate today;
        QVector<CalendarDay> days;

        QDate monthDate() const; // 无效表示 month 字段不可解析
    };

    struct HomeData
    {
        QString revision;
        QString timezone;
        QDate today;
        HomeText homeText;
        Profile profile;
        Announcement announcement;
        bool hasAnnouncement = false;
        Music music;
        QVector<TaxonomyItem> categories;
        QVector<TaxonomyItem> tags;
        QVector<TaxonomyItem> series;
        Stats stats;
        PageResult posts;

        bool isValid() const { return !revision.isEmpty(); }

        // 分类在目录中是否仍然存在（revision 变化后用于保留选中项）
        bool hasCategory(const QString &id) const;
    };

    // 解析 envelope（schema_version/revision/data）；失败时写 error 并返回 false
    bool parseHome(const QByteArray &body, HomeData *data, QString *error);
    bool parsePosts(const QByteArray &body, PageResult *page, QString *error);
    bool parseCalendar(const QByteArray &body, CalendarData *calendar, QString *error);

    // 解析错误信封 {error:{code,message,field}}；不是错误信封时返回 false
    bool parseError(const QByteArray &body, QString *code, QString *message);
} // namespace Home

// 信号参数需要在跨线程/测试场景下可被 Qt 元对象系统识别。
Q_DECLARE_METATYPE(Home::Channel)
Q_DECLARE_METATYPE(Home::HomeData)
Q_DECLARE_METATYPE(Home::PageResult)
Q_DECLARE_METATYPE(Home::CalendarData)
Q_DECLARE_METATYPE(QVector<Home::PostSummary>)

#endif //MIZUKI_QT_HOMETYPES_H
