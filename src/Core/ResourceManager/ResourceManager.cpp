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

// 场景变化后忽略旧批次响应，避免迟到的图片覆盖当前主题或断点。
void ResourceManager::loadBanner(bool mobile, bool dark)
{
    const auto generation = ++m_bannerGeneration;
    QUrl url(ResourcePath::serverBase() + "api/home/banner");
    QUrlQuery query;
    query.addQueryItem("viewport", mobile ? "mobile" : "desktop");
    query.addQueryItem("theme", dark ? "dark" : "light");
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    auto *reply = m_networkManager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation] {
        reply->deleteLater();
        if (generation != m_bannerGeneration)
            return;
        const auto entries = QJsonDocument::fromJson(reply->readAll()).object()["images"].toArray();
        if (reply->error() != QNetworkReply::NoError || entries.isEmpty())
        {
            emit bannerReady({QPixmap(ResourcePath::Local::fallbackHomeImage(1))});
            return;
        }
        auto images = std::make_shared<QList<QPixmap> >(entries.size());
        auto remaining = std::make_shared<int>(entries.size());
        for (int i = 0; i < entries.size(); ++i)
        {
            const QUrl imageUrl = reply->url().resolved(QUrl(entries[i].toObject()["url"].toString()));
            auto *imageReply = m_networkManager->get(QNetworkRequest(imageUrl));
            connect(imageReply, &QNetworkReply::finished, this,
                    [this, imageReply, generation, images, remaining, i] {
                        imageReply->deleteLater();
                        if (generation != m_bannerGeneration)
                            return;
                        if (imageReply->error() == QNetworkReply::NoError)
                            (*images)[i].loadFromData(imageReply->readAll());
                if ((*images)[i].isNull())
                    qWarning() << "轮播图片下载或解码失败:" << imageReply->url() << imageReply->errorString();
                        if (--*remaining != 0)
                            return;
                        images->removeIf([](const QPixmap &image) { return image.isNull(); });
                        if (images->isEmpty())
                            images->append(QPixmap(ResourcePath::Local::fallbackHomeImage(1)));
                        qDebug() << "轮播图片加载完成，数量:" << images->size();
                emit bannerReady(*images);
                    });
        }
    });
}

// ── 头像加载：从后端请求 → 失败回退本地资源 ──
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
        qWarning() << "加载头像失败，使用本地回退:" << reply->errorString();

    reply->deleteLater();

    if (pixmap.isNull())
        pixmap = QPixmap(ResourcePath::Local::FallbackAvatar);

    emit avatarReady(pixmap);
}
