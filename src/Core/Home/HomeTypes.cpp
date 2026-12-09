#include "HomeTypes.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <QUrlQuery>

#include <cmath>
#include <limits>

namespace
{
    constexpr int kSchemaVersion = 1;
    constexpr int kMaxPage = 1000000;
    constexpr int kMaxPageSize = 50;

    // 网络边界的严格解析：缺失字段或类型错误都失败并指出字段路径。
    // 只校验契约声明的形状，不猜测后端未来可能新增的字段。
    class Parser
    {
    public:
        bool ok = true;
        QString error;

        bool fail(const QString &field, const QString &reason)
        {
            if (ok)
            {
                ok = false;
                error = field.isEmpty() ? reason : QStringLiteral("%1: %2").arg(field, reason);
            }
            return false;
        }

        bool requireObject(const QJsonValue &value, const QString &field, QJsonObject *object)
        {
            if (!value.isObject())
                return fail(field, QStringLiteral("缺失或不是对象"));
            *object = value.toObject();
            return true;
        }

        bool requireArray(const QJsonValue &value, const QString &field, QJsonArray *array)
        {
            if (!value.isArray())
                return fail(field, QStringLiteral("缺失或不是数组"));
            *array = value.toArray();
            return true;
        }

        bool stringValue(const QJsonValue &value, const QString &field, QString *out, bool allowEmpty)
        {
            if (!value.isString())
                return fail(field, QStringLiteral("缺失或不是字符串"));
            const auto text = value.toString();
            if (!allowEmpty && text.isEmpty())
                return fail(field, QStringLiteral("不能为空"));
            *out = text;
            return true;
        }

        bool requiredString(const QJsonObject &object, const char *key, const QString &field,
                            QString *out, bool allowEmpty = false)
        {
            return stringValue(object.value(QLatin1String(key)), field, out, allowEmpty);
        }

        bool optionalString(const QJsonObject &object, const char *key, const QString &field,
                            QString *out)
        {
            const auto value = object.value(QLatin1String(key));
            if (value.isUndefined() || value.isNull())
            {
                out->clear();
                return true;
            }
            return stringValue(value, field, out, true);
        }

        // 图片地址只允许后端声明的站内 /Images/... 形式，相对路径交给 URL 基址解析。
        bool optionalImageUrl(const QJsonObject &object, const char *key, const QString &field,
                              QString *out)
        {
            if (!optionalString(object, key, field, out))
                return false;
            if (!out->isEmpty() && !out->startsWith(QLatin1String("/Images/")))
                return fail(field, QStringLiteral("必须是 /Images/ 开头的站内地址"));
            return true;
        }

        bool integerValue(const QJsonValue &value, const QString &field, int minimum, int maximum,
                          int *out)
        {
            if (!value.isDouble())
                return fail(field, QStringLiteral("缺失或不是整数"));
            const auto number = value.toDouble();
            if (!std::isfinite(number) || number != std::floor(number))
                return fail(field, QStringLiteral("不是整数"));
            if (number < minimum || number > maximum)
                return fail(field, QStringLiteral("超出允许范围"));
            *out = static_cast<int>(number);
            return true;
        }

        bool requiredInt(const QJsonObject &object, const char *key, const QString &field, int minimum,
                         int maximum, int *out)
        {
            return integerValue(object.value(QLatin1String(key)), field, minimum, maximum, out);
        }

        // null 用 -1 表示，调用方不需要再处理默认值分支
        bool optionalInt(const QJsonObject &object, const char *key, const QString &field, int minimum,
                         int *out)
        {
            const auto value = object.value(QLatin1String(key));
            if (value.isUndefined() || value.isNull())
            {
                *out = -1;
                return true;
            }
            return integerValue(value, field, minimum, std::numeric_limits<int>::max(), out);
        }

        bool requiredFlag(const QJsonObject &object, const char *key, const QString &field, bool *out)
        {
            const auto value = object.value(QLatin1String(key));
            if (!value.isBool())
                return fail(field, QStringLiteral("缺失或不是布尔值"));
            *out = value.toBool();
            return true;
        }

        bool timestampValue(const QJsonValue &value, const QString &field, QDateTime *out)
        {
            if (!value.isString())
                return fail(field, QStringLiteral("缺失或不是时间字符串"));
            const auto dateTime = QDateTime::fromString(value.toString(), Qt::ISODate);
            if (!dateTime.isValid())
                return fail(field, QStringLiteral("不是有效的 RFC3339 时间"));
            *out = dateTime;
            return true;
        }

        bool requiredTimestamp(const QJsonObject &object, const char *key, const QString &field,
                               QDateTime *out)
        {
            return timestampValue(object.value(QLatin1String(key)), field, out);
        }

        bool optionalTimestamp(const QJsonObject &object, const char *key, const QString &field,
                               QDateTime *out)
        {
            const auto value = object.value(QLatin1String(key));
            if (value.isUndefined() || value.isNull())
            {
                *out = {};
                return true;
            }
            return timestampValue(value, field, out);
        }

        bool requiredDate(const QJsonObject &object, const char *key, const QString &field, QDate *out)
        {
            const auto value = object.value(QLatin1String(key));
            if (!value.isString())
                return fail(field, QStringLiteral("缺失或不是日期字符串"));
            const auto date = QDate::fromString(value.toString(), QStringLiteral("yyyy-MM-dd"));
            if (!date.isValid())
                return fail(field, QStringLiteral("不是有效的 YYYY-MM-DD 日期"));
            *out = date;
            return true;
        }
    };

    QString listField(const QString &field, int index)
    {
        return QStringLiteral("%1[%2]").arg(field).arg(index);
    }

    bool taxonomyList(Parser &parser, const QJsonValue &value, const QString &field,
                      QVector<Home::TaxonomyItem> *items)
    {
        QJsonArray array;
        if (!parser.requireArray(value, field, &array))
            return false;
        items->clear();
        items->reserve(array.size());
        for (int i = 0; i < array.size(); ++i)
        {
            const auto itemField = listField(field, i);
            QJsonObject object;
            if (!parser.requireObject(array.at(i), itemField, &object))
                return false;
            Home::TaxonomyItem item;
            if (!parser.requiredString(object, "id", itemField + QStringLiteral(".id"), &item.id))
                return false;
            if (!parser.requiredString(object, "name", itemField + QStringLiteral(".name"), &item.name,
                                       true))
                return false;
            if (!parser.requiredInt(object, "count", itemField + QStringLiteral(".count"), 0,
                                    std::numeric_limits<int>::max(), &item.count))
                return false;
            items->append(item);
        }
        return true;
    }

    // 文章上的标签只带稳定 id/name（计数只存在于首页目录），不能复用带 count 的目录解析。
    bool tagRefList(Parser &parser, const QJsonValue &value, const QString &field,
                    QVector<Home::TaxonomyItem> *items)
    {
        QJsonArray array;
        if (!parser.requireArray(value, field, &array))
            return false;
        items->clear();
        items->reserve(array.size());
        for (int i = 0; i < array.size(); ++i)
        {
            const auto itemField = listField(field, i);
            QJsonObject object;
            if (!parser.requireObject(array.at(i), itemField, &object))
                return false;
            Home::TaxonomyItem item;
            if (!parser.requiredString(object, "id", itemField + QStringLiteral(".id"), &item.id))
                return false;
            if (!parser.requiredString(object, "name", itemField + QStringLiteral(".name"), &item.name,
                                       true))
                return false;
            items->append(item);
        }
        return true;
    }

    bool postSummary(Parser &parser, const QJsonObject &object, const QString &field,
                     Home::PostSummary *post)
    {
        if (!parser.requiredString(object, "id", field + QStringLiteral(".id"), &post->id))
            return false;
        if (!parser.requiredString(object, "title", field + QStringLiteral(".title"), &post->title))
            return false;
        if (!parser.requiredString(object, "description", field + QStringLiteral(".description"),
                                   &post->description, true))
            return false;
        if (!parser.requiredTimestamp(object, "published_at", field + QStringLiteral(".published_at"),
                                      &post->publishedAt))
            return false;
        if (!parser.optionalTimestamp(object, "updated_at", field + QStringLiteral(".updated_at"),
                                      &post->updatedAt))
            return false;

        QJsonObject category;
        if (!parser.requireObject(object.value(QStringLiteral("category")),
                                  field + QStringLiteral(".category"), &category))
            return false;
        if (!parser.requiredString(category, "id", field + QStringLiteral(".category.id"),
                                   &post->category.id))
            return false;
        if (!parser.requiredString(category, "name", field + QStringLiteral(".category.name"),
                                   &post->category.name, true))
            return false;
        if (!tagRefList(parser, object.value(QStringLiteral("tags")), field + QStringLiteral(".tags"),
                        &post->tags))
            return false;
        if (!parser.optionalString(object, "series_id", field + QStringLiteral(".series_id"),
                                   &post->seriesId))
            return false;
        if (!parser.optionalInt(object, "word_count", field + QStringLiteral(".word_count"), 0,
                                &post->wordCount))
            return false;
        if (!parser.requiredFlag(object, "pinned", field + QStringLiteral(".pinned"), &post->pinned))
            return false;
        if (!parser.requiredFlag(object, "encrypted", field + QStringLiteral(".encrypted"),
                                 &post->encrypted))
            return false;
        return parser.optionalImageUrl(object, "cover_url", field + QStringLiteral(".cover_url"),
                                       &post->coverUrl);
    }

    bool pageResult(Parser &parser, const QJsonObject &object, const QString &field,
                    Home::PageResult *result)
    {
        QJsonArray items;
        if (!parser.requireArray(object.value(QStringLiteral("items")), field + QStringLiteral(".items"),
                                 &items))
            return false;
        result->items.clear();
        result->items.reserve(items.size());
        for (int i = 0; i < items.size(); ++i)
        {
            const auto itemField = listField(field + QStringLiteral(".items"), i);
            QJsonObject itemObject;
            if (!parser.requireObject(items.at(i), itemField, &itemObject))
                return false;
            Home::PostSummary post;
            if (!postSummary(parser, itemObject, itemField, &post))
                return false;
            result->items.append(post);
        }
        if (!parser.requiredInt(object, "page", field + QStringLiteral(".page"), 1, kMaxPage,
                                &result->page))
            return false;
        if (!parser.requiredInt(object, "page_size", field + QStringLiteral(".page_size"), 1,
                                kMaxPageSize, &result->pageSize))
            return false;
        if (!parser.requiredInt(object, "total", field + QStringLiteral(".total"), 0,
                                std::numeric_limits<int>::max(), &result->total))
            return false;
        if (!parser.requiredFlag(object, "has_more", field + QStringLiteral(".has_more"),
                                 &result->hasMore))
            return false;

        QJsonObject filters;
        if (!parser.requireObject(object.value(QStringLiteral("filters")),
                                  field + QStringLiteral(".filters"), &filters))
            return false;
        if (!parser.optionalString(filters, "category_id", field + QStringLiteral(".filters.category_id"),
                                   &result->categoryId))
            return false;
        if (!parser.optionalString(filters, "tag_id", field + QStringLiteral(".filters.tag_id"),
                                   &result->tagId))
            return false;
        return parser.optionalString(filters, "series_id", field + QStringLiteral(".filters.series_id"),
                                     &result->seriesId);
    }

    bool statsObject(Parser &parser, const QJsonObject &object, const QString &field,
                     Home::Stats *stats)
    {
        const auto maximum = std::numeric_limits<int>::max();
        if (!parser.requiredInt(object, "posts", field + QStringLiteral(".posts"), 0, maximum,
                                &stats->posts))
            return false;
        if (!parser.requiredInt(object, "moments", field + QStringLiteral(".moments"), 0, maximum,
                                &stats->moments))
            return false;
        if (!parser.requiredInt(object, "categories", field + QStringLiteral(".categories"), 0, maximum,
                                &stats->categories))
            return false;
        if (!parser.requiredInt(object, "tags", field + QStringLiteral(".tags"), 0, maximum,
                                &stats->tags))
            return false;
        if (!parser.requiredInt(object, "series", field + QStringLiteral(".series"), 0, maximum,
                                &stats->series))
            return false;
        if (!parser.requiredInt(object, "words", field + QStringLiteral(".words"), 0, maximum,
                                &stats->words))
            return false;
        if (!parser.requiredInt(object, "running_days", field + QStringLiteral(".running_days"), 0,
                                maximum, &stats->runningDays))
            return false;
        return parser.optionalTimestamp(object, "last_activity",
                                        field + QStringLiteral(".last_activity"), &stats->lastActivity);
    }

    bool musicObject(Parser &parser, const QJsonObject &object, const QString &field,
                     Home::Music *music)
    {
        if (!parser.requiredFlag(object, "enabled", field + QStringLiteral(".enabled"), &music->enabled))
            return false;
        if (!parser.optionalString(object, "default_track_id",
                                   field + QStringLiteral(".default_track_id"), &music->defaultTrackId))
            return false;
        const auto volumeValue = object.value(QStringLiteral("default_volume"));
        if (!volumeValue.isDouble())
            return parser.fail(field + QStringLiteral(".default_volume"),
                               QStringLiteral("缺失或不是数值"));
        music->defaultVolume = volumeValue.toDouble();
        if (music->defaultVolume < 0.0 || music->defaultVolume > 1.0)
            return parser.fail(field + QStringLiteral(".default_volume"),
                               QStringLiteral("超出 0..1 范围"));
        if (!parser.requiredString(object, "default_mode", field + QStringLiteral(".default_mode"),
                                   &music->defaultMode))
            return false;
        if (music->defaultMode != QLatin1String("sequence"))
            return parser.fail(field + QStringLiteral(".default_mode"),
                               QStringLiteral("不支持的模式"));

        QJsonArray tracks;
        if (!parser.requireArray(object.value(QStringLiteral("tracks")),
                                 field + QStringLiteral(".tracks"), &tracks))
            return false;
        music->tracks.clear();
        music->tracks.reserve(tracks.size());
        for (int i = 0; i < tracks.size(); ++i)
        {
            const auto trackField = listField(field + QStringLiteral(".tracks"), i);
            QJsonObject trackObject;
            if (!parser.requireObject(tracks.at(i), trackField, &trackObject))
                return false;
            Home::MusicTrack track;
            if (!parser.requiredString(trackObject, "id", trackField + QStringLiteral(".id"),
                                       &track.id))
                return false;
            if (!parser.requiredString(trackObject, "title", trackField + QStringLiteral(".title"),
                                       &track.title))
                return false;
            if (!parser.requiredString(trackObject, "artist", trackField + QStringLiteral(".artist"),
                                       &track.artist, true))
                return false;
            if (!parser.optionalInt(trackObject, "duration_seconds",
                                    trackField + QStringLiteral(".duration_seconds"), 0,
                                    &track.durationSeconds))
                return false;
            if (!parser.optionalImageUrl(trackObject, "cover_url",
                                         trackField + QStringLiteral(".cover_url"), &track.coverUrl))
                return false;
            music->tracks.append(track);
        }
        return true;
    }

    bool announcementObject(Parser &parser, const QJsonObject &object, const QString &field,
                            Home::Announcement *announcement)
    {
        if (!parser.requiredString(object, "id", field + QStringLiteral(".id"), &announcement->id))
            return false;
        if (!parser.requiredString(object, "title", field + QStringLiteral(".title"),
                                   &announcement->title, true))
            return false;
        if (!parser.requiredString(object, "text", field + QStringLiteral(".text"), &announcement->text,
                                   true))
            return false;
        if (!parser.requiredFlag(object, "enabled", field + QStringLiteral(".enabled"),
                                 &announcement->enabled))
            return false;
        if (!parser.requiredFlag(object, "closable", field + QStringLiteral(".closable"),
                                 &announcement->closable))
            return false;

        const auto action = object.value(QStringLiteral("action"));
        if (action.isUndefined() || action.isNull())
            return true;

        const auto actionField = field + QStringLiteral(".action");
        QJsonObject actionObject;
        if (!parser.requireObject(action, actionField, &actionObject))
            return false;
        announcement->hasAction = true;
        if (!parser.requiredString(actionObject, "label", actionField + QStringLiteral(".label"),
                                   &announcement->actionLabel))
            return false;
        if (!parser.requiredString(actionObject, "url", actionField + QStringLiteral(".url"),
                                   &announcement->actionUrl))
            return false;
        return parser.requiredFlag(actionObject, "external", actionField + QStringLiteral(".external"),
                                   &announcement->actionExternal);
    }

    bool envelope(Parser &parser, const QByteArray &body, QJsonObject *data, QString *revision)
    {
        QJsonParseError parseError;
        const auto document = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject())
            return parser.fail(QString(), QStringLiteral("响应不是有效 JSON"));
        const auto root = document.object();
        int schemaVersion = -1;
        if (!parser.requiredInt(root, "schema_version", QStringLiteral("schema_version"), kSchemaVersion,
                                kSchemaVersion, &schemaVersion))
            return false;
        if (!parser.requiredString(root, "revision", QStringLiteral("revision"), revision))
            return false;
        return parser.requireObject(root.value(QStringLiteral("data")), QStringLiteral("data"), data);
    }
} // namespace

namespace Home
{
    QString PostsQuery::toQueryString() const
    {
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        query.addQueryItem(QStringLiteral("page_size"), QString::number(pageSize));
        if (!categoryId.isEmpty())
            query.addQueryItem(QStringLiteral("category_id"), categoryId);
        if (!tagId.isEmpty())
            query.addQueryItem(QStringLiteral("tag_id"), tagId);
        if (!seriesId.isEmpty())
            query.addQueryItem(QStringLiteral("series_id"), seriesId);
        return query.toString(QUrl::FullyEncoded);
    }

    QDate CalendarData::monthDate() const
    {
        return QDate::fromString(month + QStringLiteral("-01"), QStringLiteral("yyyy-MM-dd"));
    }

    bool HomeData::hasCategory(const QString &id) const
    {
        for (const auto &item : categories)
        {
            if (item.id == id)
                return true;
        }
        return false;
    }

    bool parseHome(const QByteArray &body, HomeData *data, QString *error)
    {
        Parser parser;
        QJsonObject payload;
        QString revision;
        if (!envelope(parser, body, &payload, &revision))
        {
            *error = parser.error;
            return false;
        }

        HomeData result;
        result.revision = revision;
        if (!parser.requiredString(payload, "timezone", QStringLiteral("data.timezone"),
                                   &result.timezone))
            goto failed;
        if (!parser.requiredDate(payload, "today", QStringLiteral("data.today"), &result.today))
            goto failed;

        {
            const auto field = QStringLiteral("data.home_text");
            QJsonObject homeText;
            if (!parser.requireObject(payload.value(QStringLiteral("home_text")), field, &homeText))
                goto failed;
            if (!parser.requiredString(homeText, "title", field + QStringLiteral(".title"),
                                       &result.homeText.title, true))
                goto failed;
            QJsonArray subtitles;
            if (!parser.requireArray(homeText.value(QStringLiteral("subtitles")),
                                     field + QStringLiteral(".subtitles"), &subtitles))
                goto failed;
            for (int i = 0; i < subtitles.size(); ++i)
            {
                QString subtitle;
                if (!parser.stringValue(subtitles.at(i),
                                        listField(field + QStringLiteral(".subtitles"), i), &subtitle,
                                        true))
                    goto failed;
                if (!subtitle.trimmed().isEmpty())
                    result.homeText.subtitles.append(subtitle);
            }
        }

        {
            const auto field = QStringLiteral("data.profile");
            QJsonObject profile;
            if (!parser.requireObject(payload.value(QStringLiteral("profile")), field, &profile))
                goto failed;
            if (!parser.requiredString(profile, "name", field + QStringLiteral(".name"),
                                       &result.profile.name, true))
                goto failed;
            if (!parser.requiredString(profile, "bio", field + QStringLiteral(".bio"), &result.profile.bio,
                                       true))
                goto failed;
            if (!parser.optionalImageUrl(profile, "avatar_url", field + QStringLiteral(".avatar_url"),
                                         &result.profile.avatarUrl))
                goto failed;
        }

        {
            const auto value = payload.value(QStringLiteral("announcement"));
            if (!value.isUndefined() && !value.isNull())
            {
                const auto field = QStringLiteral("data.announcement");
                QJsonObject announcement;
                if (!parser.requireObject(value, field, &announcement))
                    goto failed;
                if (!announcementObject(parser, announcement, field, &result.announcement))
                    goto failed;
                result.hasAnnouncement = true;
            }
        }

        {
            const auto field = QStringLiteral("data.music");
            QJsonObject music;
            if (!parser.requireObject(payload.value(QStringLiteral("music")), field, &music))
                goto failed;
            if (!musicObject(parser, music, field, &result.music))
                goto failed;
        }

        if (!taxonomyList(parser, payload.value(QStringLiteral("categories")),
                          QStringLiteral("data.categories"), &result.categories))
            goto failed;
        if (!taxonomyList(parser, payload.value(QStringLiteral("tags")), QStringLiteral("data.tags"),
                          &result.tags))
            goto failed;
        if (!taxonomyList(parser, payload.value(QStringLiteral("series")),
                          QStringLiteral("data.series"), &result.series))
            goto failed;

        {
            const auto field = QStringLiteral("data.stats");
            QJsonObject stats;
            if (!parser.requireObject(payload.value(QStringLiteral("stats")), field, &stats))
                goto failed;
            if (!statsObject(parser, stats, field, &result.stats))
                goto failed;
        }

        {
            const auto field = QStringLiteral("data.posts");
            QJsonObject posts;
            if (!parser.requireObject(payload.value(QStringLiteral("posts")), field, &posts))
                goto failed;
            if (!pageResult(parser, posts, field, &result.posts))
                goto failed;
            result.posts.revision = revision;
        }

        *data = result;
        return true;

    failed:
        *error = parser.error;
        return false;
    }

    bool parsePosts(const QByteArray &body, PageResult *result, QString *error)
    {
        Parser parser;
        QJsonObject payload;
        QString revision;
        if (!envelope(parser, body, &payload, &revision))
        {
            *error = parser.error;
            return false;
        }
        PageResult parsed;
        parsed.revision = revision;
        if (!pageResult(parser, payload, QStringLiteral("data"), &parsed))
        {
            *error = parser.error;
            return false;
        }
        *result = parsed;
        return true;
    }

    bool parseCalendar(const QByteArray &body, CalendarData *calendar, QString *error)
    {
        Parser parser;
        QJsonObject payload;
        QString revision;
        if (!envelope(parser, body, &payload, &revision))
        {
            *error = parser.error;
            return false;
        }

        CalendarData result;
        result.revision = revision;
        if (!parser.requiredString(payload, "month", QStringLiteral("data.month"), &result.month))
        {
            *error = parser.error;
            return false;
        }
        static const QRegularExpression monthPattern(QStringLiteral("^\\d{4}-(0[1-9]|1[0-2])$"));
        if (!monthPattern.match(result.month).hasMatch()
            || !QDate::fromString(result.month + QStringLiteral("-01"), QStringLiteral("yyyy-MM-dd"))
                    .isValid())
        {
            *error = QStringLiteral("data.month: 不是有效的 YYYY-MM 月份");
            return false;
        }
        if (!parser.requiredString(payload, "timezone", QStringLiteral("data.timezone"),
                                   &result.timezone))
        {
            *error = parser.error;
            return false;
        }
        if (!parser.requiredDate(payload, "today", QStringLiteral("data.today"), &result.today))
        {
            *error = parser.error;
            return false;
        }

        QJsonArray days;
        if (!parser.requireArray(payload.value(QStringLiteral("days")), QStringLiteral("data.days"),
                                 &days))
        {
            *error = parser.error;
            return false;
        }
        result.days.reserve(days.size());
        for (int i = 0; i < days.size(); ++i)
        {
            const auto field = listField(QStringLiteral("data.days"), i);
            QJsonObject object;
            if (!parser.requireObject(days.at(i), field, &object))
            {
                *error = parser.error;
                return false;
            }
            CalendarDay day;
            if (!parser.requiredDate(object, "date", field + QStringLiteral(".date"), &day.date)
                || !parser.requiredInt(object, "count", field + QStringLiteral(".count"), 0,
                                       std::numeric_limits<int>::max(), &day.count))
            {
                *error = parser.error;
                return false;
            }
            result.days.append(day);
        }
        *calendar = result;
        return true;
    }

    bool parseError(const QByteArray &body, QString *code, QString *message)
    {
        Parser parser;
        const auto document = QJsonDocument::fromJson(body);
        if (!document.isObject())
            return false;
        const auto error = document.object().value(QStringLiteral("error"));
        if (!error.isObject())
            return false;
        const auto object = error.toObject();
        return parser.requiredString(object, "code", QStringLiteral("error.code"), code)
               && parser.requiredString(object, "message", QStringLiteral("error.message"), message, true);
    }
} // namespace Home
