// 异步启动加载顺序、字体应用和普通图片的真实 HTTP 测试。
#include <QAbstractButton>
#include <QApplication>
#include <QBuffer>
#include <QImage>
#include <QFutureWatcher>
#include <QThread>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QFontDatabase>
#include "Core/ResourcePath.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QSet>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include "Core/Home/HomeTypes.h"
#include "Core/ResourceManager/ResourceManager.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Theme/ThemeModeController.h"
#include "Widgets/TypewriterLabel/TypewriterLabel.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/Pagination/Pagination.h"
#include "Core/SizeManager/SizeManager.h"
#include "Widgets/BannerCarouselWidget/BannerCarouselWidget.h"
#include <QTimer>
#include <QPointer>
#include <algorithm>
#include "index/ContentWidget.h"
#include "widget.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"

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

// 测试 HTTP 服务：提供配置、字体和图片；未注册路径返回404。
class DelayedHttpServer : public QTcpServer
{
public:
    QHash<QByteArray, int> counts;
    QStringList requests;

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
    void setDelay(const QByteArray &path, int ms) { m_delays[path] = ms; }
    void holdRoute(const QByteArray &path) { m_heldPaths.insert(path); }
    void releaseRoute(const QByteArray &path)
    {
        m_heldPaths.remove(path);
        const auto held = m_held.take(path);
        if (held.first) respond(held.first, "200 OK", "application/json", held.second);
    }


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
            requests.append(QString::fromUtf8(path));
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
                if (m_heldPaths.contains(path)) m_held.insert(path, {socket, m_json.value(path)});
                else respond(socket, "200 OK", "application/json", m_json.value(path));
            }
            else if (m_images.contains(path))
            {
                const bool blue = target.endsWith("?v=b") || path.contains("/dark/");
                const auto body = pngBytes(blue ? Qt::blue : Qt::red);
                QTimer::singleShot(m_delays.value(path), socket, [socket, body] {
                    respond(socket, "200 OK", "image/png", body);
                });
            }
            else
            {
                respond(socket, "404 Not Found", "text/plain", "missing");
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
    QHash<QByteArray, int> m_delays;
    QSet<QByteArray> m_heldPaths;
    QHash<QByteArray, QPair<QPointer<QTcpSocket>, QByteArray>> m_held;
};

} // namespace

class TestNetwork : public QObject
{
    Q_OBJECT
private slots:
    void configPathsMatchPublishedFiles()
    {
        using ResourcePath::Server::ConfigId;
        QCOMPARE(ResourcePath::Server::configPath(ConfigId::home_text), QStringLiteral("config/home_text.json"));
        QCOMPARE(ResourcePath::Server::configPath(ConfigId::profile), QStringLiteral("config/profile.json"));
        const auto meta = QMetaEnum::fromType<ConfigId>();
        QStringList paths;
        for (int i = 0; i < meta.keyCount(); ++i)
            paths.append(QFileInfo(ResourcePath::Server::configPath(static_cast<ConfigId>(meta.value(i)))).fileName());
        paths.sort();
        const QDir root(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() + "/../run/server/www");
        QCOMPARE(paths, QDir(root.filePath("config")).entryList({"*.json"}, QDir::Files, QDir::Name));
    }

    void initTestCase()
    {
        QVERIFY(m_server.listen(QHostAddress::LocalHost, 0));
        m_base = QStringLiteral("http://127.0.0.1:%1/blog/").arg(m_server.serverPort());
        const QDir root(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() + "/../run/server/www");
        for (const auto &file : QDir(root.filePath("config")).entryList({"*.json"}, QDir::Files)) {
            QFile input(root.filePath("config/" + file));
            QVERIFY(input.open(QIODevice::ReadOnly));
            const auto bytes = input.readAll();
            m_server.setJsonRoute(("/blog/config/" + file).toUtf8(), bytes);
            m_server.setJsonRoute(("/broken/config/" + file).toUtf8(), bytes);
        }
        QFile fontsFile(root.filePath(ResourcePath::Server::configPath(ResourcePath::Server::ConfigId::fonts)));
        QVERIFY(fontsFile.open(QIODevice::ReadOnly));
        for (const auto &entry : QJsonDocument::fromJson(fontsFile.readAll()).array()) {
            QFile font(root.filePath(entry.toString()));
            QVERIFY(font.open(QIODevice::ReadOnly));
            const auto path = ("/blog/" + entry.toString()).toUtf8();
            m_fontPaths.append(path);
            m_server.setJsonRoute(path, font.readAll());
        }
        QFile bannerFile(root.filePath(ResourcePath::Server::configPath(ResourcePath::Server::ConfigId::banner)));
        QVERIFY(bannerFile.open(QIODevice::ReadOnly));
        const auto groups = QJsonDocument::fromJson(bannerFile.readAll()).object();
        for (const auto &group : groups)
            for (const auto &list : group.toObject())
                for (const auto &path : list.toArray())
                    m_server.setImageRoute(("/blog/" + path.toString()).toUtf8());
        const QStringList files = {"profile.json", "music.json", "posts.json"};
        for (const auto &file : files) {
            QFile input(root.filePath("config/" + file));
            QVERIFY(input.open(QIODevice::ReadOnly));
            const auto json = QJsonDocument::fromJson(input.readAll());
            QList<QJsonObject> objects;
            if (file == "posts.json")
                for (const auto &value : json.array()) objects.append(value.toObject());
            else if (file == "music.json")
                for (const auto &value : json.object()["tracks"].toArray()) objects.append(value.toObject());
            else objects.append(json.object());
            for (const auto &object : objects) {
                const auto path = QUrl(object[file == "profile.json" ? "avatar_url" : "cover_url"].toString()).path();
                if (!path.isEmpty()) m_server.setImageRoute(("/blog/" + path).toUtf8());
            }
        }
    }

    void invalidConfigDoesNotMarkResourcesReady()
    {
        auto &resources = AppResources::instance();
        QSignalSpy ready(&resources, &AppResources::ready);
        QSignalSpy failed(&resources, &AppResources::failed);
        m_server.setJsonRoute("/broken/config/home_text.json", "not JSON");
        resources.initialize(QUrl(m_base).resolved(QUrl("../broken/")));
        QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 2000);
        QVERIFY(failed.first().first().toString().contains("home_text.json"));
        QCOMPARE(ready.count(), 0);
        QVERIFY(!resources.isReady());
    }

    void startupLoadsConfigsAndFontsBeforeWidgets()
    {
        m_server.requests.clear();
        m_server.resetCounts();
        m_server.holdRoute("/blog/config/home_text.json");
        m_server.holdRoute(m_fontPaths.first());
        auto &loader = AppResources::instance();
        QSignalSpy ready(&loader, &AppResources::ready);
        QSignalSpy failed(&loader, &AppResources::failed);
        loader.initialize(QUrl(m_base));
        Widget window; // 构造函数接入正在进行的加载，不提前创建首页卡片。
        window.resize(1600, 1000);
        window.show();
        QVERIFY(!window.findChild<ContentWidget *>());
        QVERIFY(!window.findChild<BannerCarouselWidget *>());
        QCOMPARE(ready.count(), 0);
        // 一份配置被服务端挂起，其他配置仍全部发出，证明不是串行链。
        const auto configs = QMetaEnum::fromType<ResourcePath::Server::ConfigId>();
        QTRY_COMPARE_WITH_TIMEOUT(m_server.requests.size(), configs.keyCount(), 3000);
        QStringList expected;
        for (int i = 0; i < configs.keyCount(); ++i)
            expected.append("/blog/" + ResourcePath::Server::configPath(
                static_cast<ResourcePath::Server::ConfigId>(configs.value(i))));
        auto actual = m_server.requests;
        std::sort(actual.begin(), actual.end());
        std::sort(expected.begin(), expected.end());
        QCOMPARE(actual, expected);
        QCOMPARE(ready.count(), 0);
        for (const auto &path : m_fontPaths) QCOMPARE(m_server.requestCount(path), 0);
        m_server.releaseRoute("/blog/config/home_text.json");
        // 第一份字体挂起时其余字体仍能发出，且 UI 必须继续等待。
        for (const auto &path : m_fontPaths)
            QTRY_COMPARE_WITH_TIMEOUT(m_server.requestCount(path), 1, 3000);
        QCOMPARE(ready.count(), 0);
        QVERIFY(!window.findChild<ContentWidget *>());
        m_server.releaseRoute(m_fontPaths.first());
        QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 5000);
        QCOMPARE(failed.count(), 0);
        QVERIFY(window.findChild<ContentWidget *>());
        QVERIFY(window.findChild<BannerCarouselWidget *>());
        const auto &data = loader.home();
        QCOMPARE(data.stats.posts, data.posts.size());
        QVERIFY(!data.profile.name.isEmpty());
        QVERIFY(!data.music.tracks.isEmpty());
        QVERIFY(!data.calendarDays.isEmpty());
        bool foundEncrypted = false;
        for (const auto &post : data.posts) {
            if (post.id == "encrypted-demo") {
                foundEncrypted = true;
                QCOMPARE(post.wordCount, -1);
                QVERIFY(post.coverUrl.isEmpty());
            }
        }
        QVERIFY(foundEncrypted);
        QVERIFY(QFontDatabase::families().contains("Outfit"));
        QCOMPARE(QApplication::font().families().first(), QStringLiteral("Outfit"));
        const auto requestsBefore = m_server.requests.size();
        ContentWidget page(data);
        page.applyLayout(ResponsiveLayout::forWidth(1600));
        page.resize(1600, 3000);
        page.show();
        int cards = 0;
        for (auto *child : page.findChildren<QWidget *>()) {
            if (dynamic_cast<PostCard *>(child)) ++cards;
            if (auto *stats = dynamic_cast<SiteStatsCard *>(child))
                QCOMPARE(stats->items().first().value.toInt(), data.stats.posts);
        }
        QCOMPARE(cards, qMin(UiMetrics::Pagination::PageSize, int(data.posts.size())));
        // 构造页面只读取普通图片，不再请求配置。
        for (const auto &request : m_server.requests.mid(requestsBefore)) QVERIFY(!request.endsWith(".json"));
        QVERIFY(page.grab().save("static-home-preview.png"));
    }

    void readyResourcesAreSharedWithoutDownloadingAgain()
    {
        auto &resources = AppResources::instance();
        QVERIFY(resources.isReady());
        QVERIFY(resources.parent() == nullptr);
        QSignalSpy ready(&resources, &AppResources::ready);
        resources.initialize(QUrl(m_base));
        Widget window;
        QVERIFY(window.findChild<ContentWidget *>());
        QVERIFY(window.findChild<BannerCarouselWidget *>());
        QTest::qWait(50);
        QCOMPARE(ready.count(), 0);
        const auto configs = QMetaEnum::fromType<ResourcePath::Server::ConfigId>();
        for (int i = 0; i < configs.keyCount(); ++i)
            QCOMPARE(m_server.requestCount(("/blog/" + ResourcePath::Server::configPath(
                static_cast<ResourcePath::Server::ConfigId>(configs.value(i)))).toUtf8()), 1);
    }

    void bannerTypographyMatchesReference()
    {
        Widget window;
        window.show();
        auto *title = window.findChild<QLabel *>("bannerTitle");
        auto *subtitle = window.findChild<TypewriterLabel *>();
        QVERIFY(title);
        QVERIFY(subtitle);
        subtitle->stop();
        subtitle->setText(AppResources::instance().home().homeText.subtitles.value(0));
        for (int width : {375, 768, 1600})
        {
            window.resize(width, 900);
            QCoreApplication::processEvents();
            const auto metrics = ResponsiveLayout::forWidth(width);
            QCOMPARE(title->font().weight(), QFont::Bold);
            QCOMPARE(subtitle->font().weight(), QFont::Normal);
            QVERIFY(qAbs(title->font().pointSizeF() * title->logicalDpiY() / 72.0 - metrics.titleSize) < 0.01);
            QTRY_VERIFY_WITH_TIMEOUT(qAbs(subtitle->font().pointSizeF() * subtitle->logicalDpiY() / 72.0 - metrics.subtitleSize) < 0.01, 2000);
            QCOMPARE(title->height(), qCeil(metrics.titleLineHeight));
            QVERIFY(subtitle->height() >= qCeil(metrics.subtitleLineHeight));
            QCOMPARE(subtitle->y() - title->geometry().bottom() - 1, qRound(metrics.bannerTextGap));
            QTest::qWait(100);
            auto *banner = window.findChild<BannerCarouselWidget *>();
            QVERIFY(banner);
            const auto background = banner->grabFramebuffer();
            QVERIFY(background.save(QStringLiteral("banner-frame-%1.png").arg(width)));
            QVERIFY(!background.isNull());
            const auto color = background.pixelColor(background.width() / 2, background.height() / 2);
            QVERIFY2(color.green() < 100, qPrintable(color.name()));
            QVERIFY(window.grab().save(QStringLiteral("banner-%1.png").arg(width)));
        }
    }

    void paginationAcrossBreakpoints()
    {
        Widget window;
        window.show();
        auto *pager = window.findChild<Pagination *>();
        QVERIFY(pager);
        QCOMPARE(pager->totalPages(), 3);
        auto *jump = pager->findChild<QAbstractButton *>("jumpPage");
        auto *first = pager->findChild<QAbstractButton *>("page1");
        QVERIFY(jump && first);
        for (auto theme : {Theme::Light, Theme::Dark})
        {
            ThemeModeController::controller().setAppTheme(theme);
            for (int width : {375, 767, 768, 1023, 1024, 1279, 1280, 1600})
            {
                window.resize(width, 900);
                QCoreApplication::processEvents();
                QTest::qWait(20);
                const bool desktop = pager->width() >= UiMetrics::Pagination::DesktopMinWidth;
                // 主题更新会重建页码，重新取得当前可见控件。
                for (auto *button : pager->findChildren<QAbstractButton *>())
                {
                    if (button->isHidden() || !button->isVisibleTo(pager)) continue;
                    const QRect bounds(button->mapTo(pager, QPoint()), button->size());
                    QVERIFY2(bounds.left() >= 0 && bounds.right() < pager->width(), qPrintable(QString::number(width)));
                    QVERIFY(button->height() >= 48 && button->width() >= 48);
                }
                QCOMPARE(jump->isVisibleTo(pager), !desktop);
                const QString color = theme == Theme::Light ? "light" : "dark";
                QVERIFY(pager->grab().save(QStringLiteral("pagination-%1-%2.png").arg(color).arg(width)));
            }
        }
    }

    void bannerRequestsItsOwnFramesAndChangesGroups()
    {
        auto &theme = ThemeModeController::controller();
        theme.setAppTheme(Theme::Light);
        SizeManager::manager()->setViewportSize(QSize(1600, 900));
        const QByteArray light1 = "/blog/Images/Banner/desktop/light/1.webp";
        const QByteArray light2 = "/blog/Images/Banner/desktop/light/2.webp";
        const QByteArray dark3 = "/blog/Images/Banner/desktop/dark/3.webp";
        const QByteArray mobile3 = "/blog/Images/Banner/mobile/dark/3.webp";
        m_server.resetCounts();
        BannerCarouselWidget banner;
        banner.resize(320, 120);
        banner.show();
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount(light1) >= 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount(light2) >= 1, 2000);
        auto center = [&banner] { return banner.grab().toImage().pixelColor(160, 60); };
        QTRY_VERIFY_WITH_TIMEOUT(center().red() > 160, 2000);
        QTest::qWait(50); // 等预取响应解码后，模拟6秒切换计时到期。
        QVERIFY(QMetaObject::invokeMethod(&banner, "advance", Qt::DirectConnection));
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount(light1) >= 2, 2200); // 淡出后复用槽位。
        theme.setAppTheme(Theme::Dark);
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount(dark3) >= 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(center().blue() > 160, 2000);
        SizeManager::manager()->setViewportSize(QSize(500, 900));
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCount(mobile3) >= 1, 2000);
        QCOMPARE(m_server.requestCount("/blog/config/banner.json"), 0); // 切组只取已解析的地址表。
    }

    void bannerRestartsZoomOnEveryTransition()
    {
        BannerCarouselWidget banner;
        banner.resize(320, 120);
        banner.show();
        banner.cancelRequest();
        banner.stopPlayback();
        banner._urls.clear(); // 使用本地图像，避免网络时序影响动画回归测试。
        QPixmap image(32, 12);
        image.fill(Qt::red);
        banner.setImage(image, true, true);
        QTest::qWait(100);
        const auto frame = banner.grabFramebuffer();
        QVERIFY(!frame.isNull());
        const auto pixel = frame.pixelColor(frame.width() / 2, frame.height() / 2);
        QVERIFY2(pixel.red() > 200 && pixel.green() < 30 && pixel.blue() < 30,
                 qPrintable(pixel.name()));
        QCOMPARE(banner._zoom.duration(), banner._interval.interval() + banner._fade.duration());
        const qreal startScale = banner._zoom.startValue().toReal();
        for (int transition = 0; transition < 4; ++transition) {
            banner.setImage(image, false, true);
            // 模拟轮播计时器先于动画结束触发，复现 start() 被忽略的路径。
            banner._zoom.setCurrentTime(banner._interval.interval());
            QCOMPARE(banner._zoom.state(), QAbstractAnimation::Running);
            const qreal previousScale = banner._zoom.currentValue().toReal();
            const int oldSlot = banner._current;
            banner.advance();
            QCOMPARE(banner._previous, oldSlot);
            QCOMPARE(banner._current, 1 - oldSlot);
            QCOMPARE(banner._previousScale, previousScale);
            QCOMPARE(banner._zoom.currentTime(), 0);
            QCOMPARE(banner._zoom.currentValue().toReal(), startScale);
            banner._zoom.setCurrentTime(banner._fade.duration());
            QVERIFY(banner._zoom.currentValue().toReal() > startScale);
            banner._fade.setCurrentTime(banner._fade.duration());
            QCOMPARE(banner._previous, -1);
            QCOMPARE(banner._zoom.state(), QAbstractAnimation::Running);
        }
    }

    void bannerIgnoresOldGroupAndCancelsWhenDestroyed()
    {
        ThemeModeController::controller().setAppTheme(Theme::Light);
        SizeManager::manager()->setViewportSize(QSize(1600, 900));
        const QByteArray light1 = "/blog/Images/Banner/desktop/light/1.webp";
        m_server.setDelay(light1, 300);
        auto *banner = new BannerCarouselWidget;
        banner->resize(320, 120);
        banner->show();
        QTest::qWait(30);
        ThemeModeController::controller().setAppTheme(Theme::Dark);
        auto center = [banner] { return banner->grab().toImage().pixelColor(160, 60); };
        QTRY_VERIFY_WITH_TIMEOUT(center().blue() > 160, 2000);
        QTest::qWait(350);
        QVERIFY(center().blue() > 160);
        ThemeModeController::controller().setAppTheme(Theme::Light);
        delete banner; // 在途图片请求期间销毁，不回调已销毁的控件。
        QTest::qWait(350);
        m_server.setDelay(light1, 0);
    }

    void profileAndMusicCardsRequestTheirOwnImages()
    {
        m_server.resetCounts();
        ProfileCard profile(nullptr);
        MusicPlayerCard music;
        profile.resize(280, 420);
        music.resize(280, 230);
        profile.show();
        music.show();
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCountWithPrefix("/blog/Images/Profile/") >= 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(m_server.requestCountWithPrefix("/blog/Images/Music/") >= 1, 2000);
        QCOMPARE(music.track().title, AppResources::instance().home().music.tracks.first().title);
        bool nameShown = false;
        for (auto *label : profile.findChildren<QLabel *>())
            if (label->text() == AppResources::instance().home().profile.name) nameShown = true;
        QVERIFY(nameShown);
        auto *avatar = profile.findChild<QWidget *>("avatarButton");
        auto *cover = music.findChild<QLabel *>("musicCover");
        QVERIFY(avatar && cover);
        auto isRed = [](QColor color) { return color.red() > 160 && color.blue() < 100; };
        QTRY_VERIFY_WITH_TIMEOUT(isRed(avatar->grab().toImage().pixelColor(avatar->width() / 2, avatar->height() / 2)), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(!cover->pixmap().isNull() && isRed(cover->pixmap().toImage().pixelColor(26, 26)), 2000);
    }

    void postCardsKeepImageResultsWithTheRightOwnerAndUrl()
    {
        ThemeModeController::controller().setAppTheme(Theme::Light);
        m_server.setImageRoute("/blog/cards/slow-red.png");
        m_server.setImageRoute("/blog/cards/blue.png");
        m_server.setImageRoute("/blog/cards/red.png");
        m_server.setDelay("/blog/cards/slow-red.png", 250);
        PostCardData first;
        first.id = "one";
        first.title = "One";
        first.hasCover = true;
        first.coverUrl = QUrl("cards/slow-red.png");
        PostCard one(first);
        auto second = first;
        second.id = "two";
        second.coverUrl = QUrl("cards/red.png");
        PostCard two(second);
        for (auto *card : {&one, &two}) {
            card->setCompact(false);
            card->resize(600, card->heightForWidth(600));
            card->show();
        }
        first.coverUrl = QUrl("cards/blue.png?v=b");
        one.setData(first);
        auto center = [](PostCard &card) {
            return card.grab().toImage().pixelColor(504, card.height() / 2);
        };
        auto isBlue = [&] { const auto color = center(one); return color.blue() > 160 && color.red() < 100; };
        auto isRed = [&] { const auto color = center(two); return color.red() > 160 && color.blue() < 100; };
        QTRY_VERIFY_WITH_TIMEOUT(isBlue(), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(isRed(), 2000);
        QTest::qWait(300);
        QVERIFY(isBlue()); // 旧 URL 的迟到图片不能覆盖新封面。
        QVERIFY(isRed());  // 另一个卡片不接受本卡片的图片结果。
        m_server.setDelay("/blog/cards/slow-red.png", 0);
    }

    void imageRequestsAreAsynchronousAndBoundToContext()
    {
        const auto base = QUrl(m_base).resolved(QUrl("../"));
        QObject context;
        QSignalSpy images(&AppResources::instance(), &AppResources::imageReady);
        const auto url = base.resolved(QUrl("ok"));
        AppResources::instance().requestImage(url, &context);
        QCOMPARE(images.count(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(images.count(), 1, 2000);
        QCOMPARE(images.first().at(0).value<QObject *>(), &context);
        QCOMPARE(images.first().at(1).toUrl(), url);
        QVERIFY(!images.first().at(2).value<QPixmap>().isNull());
        bool failed = false;
        auto *request = ResourceManager::manager().loadResource(base.resolved(QUrl("fail")), &context);
        connect(&ResourceManager::manager(), &ResourceManager::resourceFinished, &context,
            [request, &failed](QNetworkReply *finished, const QByteArray &, const QString &error) {
                if (finished == request) failed = !error.isEmpty();
            });
        QTRY_VERIFY_WITH_TIMEOUT(failed, 2000);
        auto *temporary = new QObject;
        AppResources::instance().requestImage(url, temporary);
        delete temporary;
        QTest::qWait(50);
        QCOMPARE(images.count(), 1);

    }

    void imageDecodeCompletionRespectsContextAndGuiThread()
    {
        auto &resources = AppResources::instance();
        const auto base = QUrl(m_base).resolved(QUrl("../"));
        QSignalSpy images(&resources, &AppResources::imageReady);
        QObject context;
        bool deliveredOnGuiThread = false;
        connect(&resources, &AppResources::imageReady, &context,
            [&](QObject *, const QUrl &, const QPixmap &) {
                deliveredOnGuiThread = QThread::currentThread() == qApp->thread();
            }, Qt::DirectConnection);
        resources.requestImage(base.resolved(QUrl("ok")), &context);
        QTRY_COMPARE_WITH_TIMEOUT(images.count(), 1, 2000);
        QVERIFY(deliveredOnGuiThread);
        QCOMPARE(images.first().at(2).value<QPixmap>().toImage().pixelColor(0, 0), QColor(Qt::red));
        QTRY_VERIFY(resources.findChildren<QFutureWatcherBase *>().isEmpty());

        // 下载完成后销毁请求者：此时解码已提交，完成通知尚未分发。
        auto *temporary = new QObject;
        auto *request = resources.requestImage(base.resolved(QUrl("ok")), temporary);
        bool downloaded = false;
        connect(&ResourceManager::manager(), &ResourceManager::resourceFinished, &context,
            [&](QNetworkReply *finished, const QByteArray &, const QString &) {
                if (finished == request) {
                    delete temporary;
                    temporary = nullptr;
                    downloaded = true;
                }
            });
        QTRY_VERIFY_WITH_TIMEOUT(downloaded, 2000);
        QTRY_VERIFY(resources.findChildren<QFutureWatcherBase *>().isEmpty());
        QCOMPARE(images.count(), 1);

        m_server.setJsonRoute("/invalid-image", "not an image");
        bool invalidDownloaded = false;
        auto *invalidRequest = resources.requestImage(base.resolved(QUrl("invalid-image")), &context);
        connect(&ResourceManager::manager(), &ResourceManager::resourceFinished, &context,
            [&](QNetworkReply *finished, const QByteArray &, const QString &) {
                if (finished == invalidRequest) invalidDownloaded = true;
            });
        const int previous = m_server.requestCount("/invalid-image");
        QTRY_VERIFY(m_server.requestCount("/invalid-image") > previous);
        QTRY_VERIFY(invalidDownloaded);
        QTRY_VERIFY(resources.findChildren<QFutureWatcherBase *>().isEmpty());
        QCOMPARE(images.count(), 1);
    }

private:
    DelayedHttpServer m_server;
    QString m_base;
    QList<QByteArray> m_fontPaths;
};
QTEST_MAIN(TestNetwork)
#include "tst_network.moc"
