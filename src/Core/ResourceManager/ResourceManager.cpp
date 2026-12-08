#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>
#include <memory>
#include "ResourceManager.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "Core/ResourcePath.h"

ResourceManager &ResourceManager::manager()
{
    static auto inst = new ResourceManager(qApp);
    return *inst;
}

ResourceManager::ResourceManager(QObject *parent) :
    QObject(parent),
    m_networkManager(new QNetworkAccessManager(this)) {}

// 异步加载字体 — 每个 URL 独立发起 HTTP 请求
void ResourceManager::loadFonts()
{
    qDebug() << "开始加载字体...";
    const auto &fontUrls = ResourcePath::Server::Fonts;
    const int total = static_cast<int>(fontUrls.size());
    auto completed = std::make_shared<int>(0);

    for (const QString &url: fontUrls)
    {
        QNetworkReply *reply = m_networkManager->get(QNetworkRequest(QUrl(ResourcePath::serverBase() + url)));
        connect(reply,
                &QNetworkReply::finished,
                this,
                [this, reply, url, completed, total]() {
                    if (reply->error() != QNetworkReply::NoError)
                        qWarning() << "字体下载失败:" << url << reply->errorString();
                    else
                    {
                        const int id = QFontDatabase::addApplicationFontFromData(reply->readAll());
                        if (id < 0)
                            qWarning() << "Font registration failed:" << url;
                        else
                            qDebug() << "Font registered:" << url << QFontDatabase::applicationFontFamilies(id);
                    }
                    reply->deleteLater();
                    (*completed)++;
                    if (*completed >= total)
                        emit allFontsLoaded();
                }
        );
    }
}

// 请求截止时间由轮播组件的切换周期决定。
QNetworkReply *ResourceManager::startBannerRequest(const QUrl &url, bool fresh)
{
    QNetworkRequest request(url);
    if (fresh)
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    auto *reply = m_networkManager->get(request);
    m_bannerReply = reply;
    return reply;
}

void ResourceManager::cancelBannerRequest()
{
    ++m_bannerGeneration;
    if (m_bannerReply)
        m_bannerReply->abort();
    m_bannerReply = nullptr;
}

void ResourceManager::loadBanner(bool mobile, bool dark)
{
    cancelBannerRequest();
    m_bannerUrls.clear();
    m_lastBannerUrl.clear();
    m_nextBannerIndex = 0;
    m_bannerListUrl = QUrl(ResourcePath::serverBase() + "api/home/banner");
    QUrlQuery query;
    query.addQueryItem("viewport", mobile ? "mobile" : "desktop");
    query.addQueryItem("theme", dark ? "dark" : "light");
    m_bannerListUrl.setQuery(query);
    emit bannerLoading();
    loadNextBannerImage();
}

void ResourceManager::requestBannerList()
{
    const auto generation = m_bannerGeneration;
    auto *reply = startBannerRequest(m_bannerListUrl, true);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation] {
        reply->deleteLater();
        if (generation != m_bannerGeneration)
            return;
        m_bannerReply = nullptr;
        if (reply->error() != QNetworkReply::NoError)
            return; // 清单失败后，由下一次切换周期重试。
        const auto entries = QJsonDocument::fromJson(reply->readAll()).object()["images"].toArray();
        for (const auto &entry : entries)
        {
            const QString path = entry.toObject()["url"].toString();
            if (!path.isEmpty())
                m_bannerUrls.append(reply->url().resolved(QUrl(path)));
        }
        if (!m_bannerUrls.isEmpty())
            loadNextBannerImage();
    });
}

void ResourceManager::loadNextBannerImage()
{
    cancelBannerRequest();
    if (m_bannerUrls.isEmpty())
    {
        requestBannerList();
        return;
    }
    if (m_bannerUrls.size() == 1 && m_bannerUrls.first() == m_lastBannerUrl)
        return;

    // 请求发出时推进索引。失败地址仍在清单中，下轮照常尝试。
    if (m_bannerUrls[m_nextBannerIndex] == m_lastBannerUrl)
        m_nextBannerIndex = (m_nextBannerIndex + 1) % m_bannerUrls.size();
    const QUrl url = m_bannerUrls[m_nextBannerIndex];
    m_nextBannerIndex = (m_nextBannerIndex + 1) % m_bannerUrls.size();
    const auto generation = m_bannerGeneration;
    auto *reply = startBannerRequest(url);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, url] {
        reply->deleteLater();
        if (generation != m_bannerGeneration)
            return;
        m_bannerReply = nullptr;
        QPixmap image;
        if (reply->error() == QNetworkReply::NoError)
            image.loadFromData(reply->readAll());
        if (image.isNull())
        {
            qWarning() << "Banner 图片下载或解码失败:" << url << reply->errorString();
            return; // 保持当前画面，下一个周期继续请求后续图片。
        }
        const bool first = m_lastBannerUrl.isEmpty();
        m_lastBannerUrl = url;
        emit bannerImageReady(image, first, m_bannerUrls.size() > 1);
    });
}

// ── 头像加载 ──
void ResourceManager::loadAvatar()
{
    const auto url = ResourcePath::serverBase() + ResourcePath::Server::avatarUrl();
    const auto *reply = m_networkManager->get(QNetworkRequest(QUrl(url)));
    connect(reply, &QNetworkReply::finished, this, &ResourceManager::onAvatarReplyFinished);
}

void ResourceManager::onAvatarReplyFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());

    QPixmap pixmap;
    if (reply->error() == QNetworkReply::NoError)
        pixmap.loadFromData(reply->readAll());
    else
        qWarning() << "加载头像失败:" << reply->errorString();

    reply->deleteLater();

    if (!pixmap.isNull())
        emit avatarReady(pixmap);
}

// TODO: 正式文章数据接入后改由文章资源地址驱动。
void ResourceManager::loadDemoPostCover()
{
    auto *reply = m_networkManager->get(QNetworkRequest(QUrl(ResourcePath::serverBase() + "api/demo/post-cover")));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        QPixmap cover;
        if (reply->error() == QNetworkReply::NoError)
            cover.loadFromData(reply->readAll());
        if (!cover.isNull()) emit demoPostCoverReady(cover);
        else qWarning() << "测试文章封面加载失败:" << reply->errorString();
        reply->deleteLater();
    });
}

// TODO: UI 原型临时入口，后续由曲目数据中的封面地址驱动。
void ResourceManager::loadDemoMusicCover()
{
    auto *reply = m_networkManager->get(QNetworkRequest(QUrl(ResourcePath::serverBase() + "api/demo/music-cover")));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        QPixmap cover;
        if (reply->error() == QNetworkReply::NoError)
            cover.loadFromData(reply->readAll());
        if (!cover.isNull()) emit demoMusicCoverReady(cover);
        else qWarning() << "测试音乐封面加载失败:" << reply->errorString();
        reply->deleteLater();
    });
}
