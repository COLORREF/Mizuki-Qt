//
// 网络行为测试：真实本地 HTTP 服务，验证
//  1) 普通图片请求有绝对截止时间，超时会释放 4 并发槽位；
//  2) 排队任务在上下文销毁后不再启动，在途任务随上下文销毁取消；
//  3) 图片失败会以错误形式通知调用方，而不是静默返回空图；
//  4) JSON 请求的超时与取消语义；
//  5) 真实在途请求（首页、已加载页面后的分类/月历）期间析构页面不崩溃；
//  6) 同一路径媒体文件的内容变化通过版本参数端到端生效（R2-2）。
//

#include <QAbstractButton>
#include <QApplication>
#include <QBuffer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QSet>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include "Core/Home/HomeApiClient.h"
#include "Core/Home/HomeTypes.h"
#include "Core/ResourceManager/ResourceManager.h"
#include "index/ContentWidget.h"

namespace
{
QByteArray pngBytes(const QColor &color)
{
    QImage image(8, 8, QImage::Format_ARGB32);
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// 最小可解析的首页响应：头像与音乐封面地址由调用方给出，便于验证版本参数。
QByteArray homeJson(const QString &avatarUrl, const QString &coverUrl)
{
    const QJsonObject track{{"id", "track-1"},
                            {"title", "曲目"},
                            {"artist", "歌手"},
                            {"duration_seconds", 241},
                            {"cover_url", coverUrl}};
    const QJsonObject music{{"enabled", true},
                            {"default_track_id", "track-1"},
                            {"default_volume", 0.7},
                            {"default_mode", "sequence"},
                            {"tracks", QJsonArray{track}}};
    const QJsonObject profile{{"name", "Shirone"}, {"bio", "bio"}, {"avatar_url", avatarUrl}};
    const QJsonObject stats{{"posts", 1},
                            {"moments", 0},
                            {"categories", 1},
                            {"tags", 0},
                            {"series", 0},
                            {"words", 10},
                            {"running_days", 5},
                            {"last_activity", QJsonValue::Null}};
    const QJsonObject category{{"id", "category-guides"}, {"name", "Guides"}, {"count", 1}};
    const QJsonObject post{{"id", "post-1"},
                           {"title", "Post"},
                           {"published_at", "2026-08-20T00:00:00+08:00"},
                           {"updated_at", QJsonValue::Null},
                           {"description", "d"},
                           {"category", QJsonObject{{"id", "category-guides"}, {"name", "Guides"}}},
                           {"tags", QJsonArray{}},
                           {"series_id", QJsonValue::Null},
                           {"word_count", 10},
                           {"pinned", false},
                           {"encrypted", false},
                           {"cover_url", QJsonValue::Null}};
    const QJsonObject posts{{"items", QJsonArray{post}},
                            {"page", 1},
                            {"page_size", 10},
                            {"total", 1},
                            {"has_more", false},
                            {"filters", QJsonObject{{"category_id", QJsonValue::Null},
                                                    {"tag_id", QJsonValue::Null},
                                                    {"series_id", QJsonValue::Null}}}};
    const QJsonObject data{{"timezone", "Asia/Shanghai"},
                           {"today", "2026-12-09"},
                           {"home_text", QJsonObject{{"title", "Shirone"},
                                                     {"subtitles", QJsonArray{"副标题"}}}},
                           {"profile", profile},
                           {"announcement", QJsonObject{{"id", "welcome"},
                                                        {"enabled", false},
                                                        {"title", "公告"},
                                                        {"text", "t"},
                                                        {"closable", true},
                                                        {"action", QJsonValue::Null}}},
                           {"music", music},
                           {"categories", QJsonArray{category}},
                           {"tags", QJsonArray{}},
                           {"series", QJsonArray{}},
                           {"stats", stats},
                           {"posts", posts}};
    const QJsonObject envelope{{"schema_version", 1}, {"revision", "rev-a"}, {"data", data}};
    return QJsonDocument(envelope).toJson(QJsonDocument::Compact);
}

// 极简 HTTP 服务：/ok 立即返回 PNG，/fail 返回 500，注册过的路径返回 JSON 或图片，
// 其余路径挂起不响应（模拟慢接口）。
class DelayedHttpServer : public QTcpServer
{
public:
    QHash<QByteArray, int> counts;

    int requestCount(const QByteArray &target) const { return counts.value(target); }

    int requestCountWithPrefix(const QByteArray &prefix) const
    {
        int total = 0;
        for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        {
            if (it.key().startsWith(prefix))
                total += it.value();
        }
        return total;
    }

    void resetCounts() { counts.clear(); }

    void setJsonRoute(const QByteArray &path, const QByteArray &body) { m_json.insert(path, body); }

    void setImageRoute(const QByteArray &path) { m_images.insert(path); }

    int heldSocketCount() const { return m_held.size(); }

protected:
    void incomingConnection(qintptr handle) override
    {
        auto *socket = new QTcpSocket(this);
        socket->setSocketDescriptor(handle);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
            QByteArray data = socket->readAll();
            if (!data.contains("\r\n\r\n") || socket->property("handled").toBool())
                return;
            socket->setProperty("handled", true);
            const QByteArray requestLine = data.left(data.indexOf("\r\n"));
            const QByteArray target = requestLine.split(' ').value(1);
            const int queryStart = target.indexOf('?');
            const QByteArray path = queryStart < 0 ? target : target.left(queryStart);
            ++counts[target];
            if (path == "/ok")
            {
                respond(socket, "200 OK", "image/png", pngBytes(Qt::red));
            }
            else if (path == "/fail")
            {
                respond(socket, "500 Internal Server Error", "text/plain", "boom");
            }
            else if (m_json.contains(path))
            {
                respond(socket, "200 OK", "application/json", m_json.value(path));
            }
            else if (m_images.contains(path))
            {
                // 同一路径不同版本参数返回不同字节，模拟文件被替换但 URL 路径不变。
                const bool secondVersion = target.contains("v=b");
                respond(socket, "200 OK", "image/png",
                        pngBytes(secondVersion ? Qt::blue : Qt::red));
            }
            else
            {
                m_held.append(socket); // 挂起：模拟慢图/慢接口
            }
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QTcpSocket::deleteLater);
    }

private:
    static void respond(QTcpSocket *socket, const QByteArray &status, const QByteArray &type,
                        const QByteArray &body)
    {
        QByteArray header = "HTTP/1.1 " + status + "\r\nContent-Type: " + type
            + "\r\nContent-Length: " + QByteArray::number(body.size())
            + "\r\nConnection: close\r\n\r\n";
        socket->write(header + body);
        socket->flush();
        socket->disconnectFromHost();
    }

    QHash<QByteArray, QByteArray> m_json;
    QSet<QByteArray> m_images;
    QList<QTcpSocket *> m_held;
};

bool isReddish(const QColor &color) { return color.red() > 160 && color.blue() < 100; }

bool isBluish(const QColor &color) { return color.blue() > 160 && color.red() < 100; }
} // namespace

class TestNetwork : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qRegisterMetaType<Home::Channel>("Home::Channel");
        qRegisterMetaType<Home::HomeData>("Home::HomeData");
        qRegisterMetaType<Home::PageResult>("Home::PageResult");
        qRegisterMetaType<Home::CalendarData>("Home::CalendarData");
        QVERIFY(m_server.listen(QHostAddress::LocalHost, 0));
        m_base = QStringLiteral("http://127.0.0.1:%1/").arg(m_server.serverPort());
        ResourceManager::manager().setImageTimeoutMs(250);
    }

    void cleanupTestCase()
    {
        ResourceManager::manager().setImageTimeoutMs(8000);
        m_server.close();
    }

    void imageTimeoutReleasesQueueSlot()
    {
        int timedOut = 0;
        for (int i = 0; i < 4; ++i)
        {
            auto *context = new QObject(this);
            ResourceManager::manager().requestImage(
                QUrl(m_base + QStringLiteral("slow")), context,
                [&timedOut](const ResourceManager::ImageResult &result) {
                    if (!result.error.isEmpty())
                        ++timedOut;
                });
        }
        QTRY_COMPARE_WITH_TIMEOUT(m_server.requestCount("/slow"), 4, 2000);

        bool fifthSucceeded = false;
        auto *fifthContext = new QObject(this);
        ResourceManager::manager().requestImage(
            QUrl(m_base + QStringLiteral("ok")), fifthContext,
            [&fifthSucceeded](const ResourceManager::ImageResult &result) {
                fifthSucceeded = result.error.isEmpty() && !result.pixmap.isNull();
            });

        // 只有 4 个慢请求超时释放槽位后，排队中的第 5 个才会开始并成功
        QTRY_VERIFY_WITH_TIMEOUT(fifthSucceeded, 4000);
        QTRY_COMPARE_WITH_TIMEOUT(timedOut, 4, 4000);
    }

    void queuedImageIsDroppedWhenContextDies()
    {
        for (int i = 0; i < 4; ++i)
        {
            auto *context = new QObject(this);
            ResourceManager::manager().requestImage(QUrl(m_base + QStringLiteral("slow")),
                                                    context, [](const ResourceManager::ImageResult &) {});
        }

        auto *queuedContext = new QObject(this);
        ResourceManager::manager().requestImage(QUrl(m_base + QStringLiteral("queued")), queuedContext,
                                                [](const ResourceManager::ImageResult &) {});
        delete queuedContext;

        QTest::qWait(600); // 大于图片超时：4 个慢请求已释放槽位并推动队列
        QCOMPARE(m_server.requestCount("/queued"), 0); // 上下文已销毁的排队任务不会启动
    }

    void imageFailureIsReported()
    {
        QString error;
        auto *context = new QObject(this);
        ResourceManager::manager().requestImage(
            QUrl(m_base + QStringLiteral("fail")), context,
            [&error](const ResourceManager::ImageResult &result) { error = result.error; });
        QTRY_VERIFY_WITH_TIMEOUT(!error.isEmpty(), 4000);
    }

    void homeApiReportsAbsoluteTimeout()
    {
        HomeApiClient api;
        api.setBaseUrl(QUrl(m_base));
        api.setTimeoutMs(300);
        QSignalSpy failedSpy(&api, &HomeApiClient::requestFailed);
        api.fetchHome();
        QVERIFY(failedSpy.wait(4000));
        const QString message = failedSpy.first().at(2).toString();
        QVERIFY2(message.contains(QStringLiteral("超时")), qPrintable(message));
        QCOMPARE(m_server.requestCount("/api/v1/home"), 1);
    }

    // R2-5：首页请求真实在途时析构页面，先确认本次请求到达，再销毁并保证不崩溃。
    void contentWidgetSurvivesDestroyDuringInFlightHome()
    {
        m_server.resetCounts();
        auto *api = new HomeApiClient;
        api->setBaseUrl(QUrl(m_base));
        api->setTimeoutMs(5000);
        {
            ContentWidget widget(api, nullptr);
            widget.start();
            QTRY_COMPARE_WITH_TIMEOUT(m_server.requestCount("/api/v1/home"), 1, 4000);
            // 请求已被服务端接收并挂起（真正在途），此时销毁页面。
            QVERIFY(m_server.heldSocketCount() > 0);
        }
        QTest::qWait(300);
        // 走到这里说明析构与后续事件处理没有崩溃；页面销毁后不会再发起新请求。
        QCOMPARE(m_server.requestCount("/api/v1/home"), 1);
    }

    // R2-5：页面已加载后，分类筛选与月历请求在途时析构页面。
    void contentWidgetSurvivesDestroyDuringInFlightFeedRequests()
    {
        m_server.resetCounts();
        m_server.setJsonRoute("/api/v1/home", homeJson(QStringLiteral("/Images/avatar.png?v=a"),
                                                       QStringLiteral("/Images/Music/track.png?v=a")));
        auto *api = new HomeApiClient;
        api->setBaseUrl(QUrl(m_base));
        api->setTimeoutMs(5000);
        {
            ContentWidget widget(api, nullptr);
            widget.resize(1000, 800);
            widget.show();
            widget.start();
            QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCountWithPrefix("/api/v1/calendar") == 1, 4000);

            QAbstractButton *pill = nullptr;
            const auto buttons = widget.findChildren<QAbstractButton *>();
            for (QAbstractButton *button : buttons)
            {
                if (button->property("categoryId").toString() == QStringLiteral("category-guides"))
                {
                    pill = button;
                    break;
                }
            }
            QVERIFY2(pill, "分类栏没有渲染出分类按钮");
            pill->click();
            QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCountWithPrefix("/api/v1/posts") == 1, 4000);
            // 分类请求已在途挂起，此时销毁页面。
            QVERIFY(m_server.heldSocketCount() > 0);
        }
        QTest::qWait(300);
        QCOMPARE(m_server.requestCountWithPrefix("/api/v1/posts"), 1);
    }

    // R2-2：同一路径媒体文件被替换后，版本参数变化必须真正取到新字节。
    void mediaVersionChangeReloadsAvatarAndMusicCover()
    {
        m_server.resetCounts();
        m_server.setImageRoute("/Images/avatar.png");
        m_server.setImageRoute("/Images/Music/track.png");
        m_server.setJsonRoute("/api/v1/home", homeJson(QStringLiteral("/Images/avatar.png?v=a"),
                                                       QStringLiteral("/Images/Music/track.png?v=a")));
        auto *api = new HomeApiClient;
        api->setBaseUrl(QUrl(m_base));
        api->setTimeoutMs(5000);
        ContentWidget widget(api, nullptr);
        widget.resize(1000, 800);
        widget.show();
        widget.start();

        auto *avatar = widget.findChild<QAbstractButton *>(QStringLiteral("avatarButton"));
        auto *cover = widget.findChild<QLabel *>(QStringLiteral("musicCover"));
        QVERIFY(avatar);
        QVERIFY(cover);
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount("/Images/avatar.png?v=a") == 1, 4000);
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount("/Images/Music/track.png?v=a") == 1, 4000);
        QTRY_VERIFY_WITH_TIMEOUT(isReddish(avatar->grab().toImage().pixelColor(avatar->width() / 2,
                                                                              avatar->height() / 2)),
                                 4000);
        QTRY_VERIFY_WITH_TIMEOUT(isReddish(cover->grab().toImage().pixelColor(cover->width() / 2,
                                                                             cover->height() / 2)),
                                 4000);

        // 版本不变时刷新不重复下载媒体。
        widget.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCountWithPrefix("/api/v1/home") >= 2, 4000);
        QTest::qWait(300);
        QCOMPARE(m_server.requestCount("/Images/avatar.png?v=a"), 1);
        QCOMPARE(m_server.requestCount("/Images/Music/track.png?v=a"), 1);

        // 文件被替换：路径不变、版本参数变化，必须重新下载并显示新字节。
        m_server.setJsonRoute("/api/v1/home", homeJson(QStringLiteral("/Images/avatar.png?v=b"),
                                                       QStringLiteral("/Images/Music/track.png?v=b")));
        widget.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount("/Images/avatar.png?v=b") == 1, 4000);
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount("/Images/Music/track.png?v=b") == 1, 4000);
        QTRY_VERIFY_WITH_TIMEOUT(isBluish(avatar->grab().toImage().pixelColor(avatar->width() / 2,
                                                                            avatar->height() / 2)),
                                 4000);
        QTRY_VERIFY_WITH_TIMEOUT(isBluish(cover->grab().toImage().pixelColor(cover->width() / 2,
                                                                           cover->height() / 2)),
                                 4000);
        QVERIFY(m_server.requestCountWithPrefix("/Images/avatar.png") == 2);
        QVERIFY(m_server.requestCountWithPrefix("/Images/Music/track.png") == 2);
    }

private:
    DelayedHttpServer m_server;
    QString m_base;
};

QTEST_MAIN(TestNetwork)
#include "tst_network.moc"
