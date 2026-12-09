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
#include <QTimer>

#include "Core/ResourcePath.h"

ResourceManager &ResourceManager::manager()
{
    static auto inst = new ResourceManager(qApp);
    return *inst;
}

ResourceManager::ResourceManager(QObject *parent) :
    QObject(parent),
    m_networkManager(new QNetworkAccessManager(this)) {}

// ── 通用图片请求 ──
// 队列只做并发上限控制：同时最多 kMaxParallelImages 个下载，其余排队。
// 每个任务有独立截止时间；上下文销毁、取消、超时都会释放槽位并推动队列，
// 因此 4 个卡住的下载不会永久堵住后续请求。
quint64 ResourceManager::requestImage(const QUrl &url, QObject *context, ImageCallback callback)
{
    if (!url.isValid() || context == nullptr || !callback)
        return 0;
    const quint64 requestId = ++m_nextImageRequestId;
    m_imageTasks.insert(requestId, ImageTask{url, context, std::move(callback), nullptr});
    m_pendingImageIds.append(requestId);
    pumpImageQueue();
    return requestId;
}

int ResourceManager::imageTimeoutMs() const
{
    return m_imageTimeoutMs;
}

void ResourceManager::setImageTimeoutMs(int milliseconds)
{
    m_imageTimeoutMs = qMax(1, milliseconds);
}

void ResourceManager::cancelImage(quint64 requestId)
{
    if (requestId == 0)
        return;
    m_pendingImageIds.removeAll(requestId);
    if (const auto it = m_imageTasks.find(requestId); it != m_imageTasks.end())
    {
        stopImageDeadline(it.value());
        m_imageTasks.erase(it);
    }
    if (auto reply = m_activeImageReplies.take(requestId))
    {
        // abort 可能同步触发 finished，此时任务已从映射移除，回调不会触发
        reply->abort();
        reply->deleteLater();
    }
    pumpImageQueue();
}

void ResourceManager::pumpImageQueue()
{
    while (m_activeImageReplies.size() < kMaxParallelImages && !m_pendingImageIds.isEmpty())
        startImageTask(m_pendingImageIds.takeFirst());
}

void ResourceManager::startImageTask(quint64 requestId)
{
    const auto it = m_imageTasks.find(requestId);
    if (it == m_imageTasks.end())
        return;

    // 排队期间上下文已销毁：直接丢弃，不占用并发槽位
    if (it->context.isNull())
    {
        m_imageTasks.erase(it);
        return;
    }

    // 带版本参数的资源 URL 变更即代表字节变更，必须从网络取新内容；
    // 普通图片（如 Banner）沿用常规缓存策略，避免每次刷新都重复下载。
    QNetworkRequest request(it->url);
    if (it->url.hasQuery())
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                             QNetworkRequest::AlwaysNetwork);
    auto *reply = m_networkManager->get(request);
    m_activeImageReplies.insert(requestId, reply);

    auto *deadline = new QTimer(this);
    deadline->setSingleShot(true);
    connect(deadline, &QTimer::timeout, this, [this, requestId] { expireImageTask(requestId); });
    deadline->start(m_imageTimeoutMs);
    it->deadline = deadline;

    connect(it->context.data(), &QObject::destroyed, this,
            [this, requestId] { cancelImage(requestId); });
    connect(reply, &QNetworkReply::finished, this, [this, requestId, reply] {
        finishImageTask(requestId, reply);
    });
}

void ResourceManager::stopImageDeadline(const ImageTask &task)
{
    if (task.deadline)
    {
        task.deadline->stop();
        task.deadline->deleteLater();
    }
}

void ResourceManager::deliverImageResult(const ImageTask &task, const ImageResult &result)
{
    if (task.context.isNull())
    {
        qDebug() << "图片回调上下文已销毁，丢弃结果:" << task.url.toString();
        return;
    }
    if (!result.error.isEmpty())
        qWarning() << "图片请求失败:" << task.url.toString() << result.error;
    task.callback(result);
}

void ResourceManager::finishImageTask(quint64 requestId, QNetworkReply *reply)
{
    m_activeImageReplies.remove(requestId);
    const auto it = m_imageTasks.find(requestId);
    if (it == m_imageTasks.end())
    {
        // 已取消或已超时：丢弃响应，回调不再触发
        reply->deleteLater();
        return;
    }
    const ImageTask task = it.value();
    m_imageTasks.erase(it);
    stopImageDeadline(task);

    ImageResult result;
    if (reply->error() == QNetworkReply::NoError)
    {
        if (!result.pixmap.loadFromData(reply->readAll()))
            result.error = QStringLiteral("图片解码失败");
    }
    else
    {
        result.error = reply->errorString().isEmpty() ? QStringLiteral("图片下载失败")
                                                      : reply->errorString();
    }
    reply->deleteLater();

    deliverImageResult(task, result);
    pumpImageQueue();
}

void ResourceManager::expireImageTask(quint64 requestId)
{
    const auto it = m_imageTasks.find(requestId);
    if (it == m_imageTasks.end())
        return;
    const ImageTask task = it.value();
    m_imageTasks.erase(it);
    if (auto reply = m_activeImageReplies.take(requestId))
    {
        // 先摘除映射再 abort：abort 触发的 finished 不会二次回调
        reply->abort();
        reply->deleteLater();
    }
    stopImageDeadline(task);
    deliverImageResult(task, ImageResult{QPixmap(), QStringLiteral("图片请求超时")});
    pumpImageQueue();
}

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
