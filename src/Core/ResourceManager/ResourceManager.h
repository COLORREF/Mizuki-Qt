#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include <QObject>
#include <QPixmap>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

// ============================================================
// 资源管理器 (全局单例) — 负责从服务器异步下载各类资源
// ============================================================
// 加载策略分两种：
//   批量(Eager)  — 字体
//                 程序启动时一次性全部拉取，就绪后 emit all*Loaded()
//   按需(Lazy)   — 图片
//                 Banner 从后端清单取得资源地址
//                 WASM 场景下浏览器自动处理 HTTP 缓存，无需应用层再次缓存
// ============================================================
class ResourceManager : public QObject
{
    Q_OBJECT

public:
    static ResourceManager &manager();

    ResourceManager(const ResourceManager &) = delete;

    ResourceManager &operator=(const ResourceManager &) = delete;

    // 通用图片请求结果：error 非空即失败，调用方可依此重试或显示失败态。
    struct ImageResult
    {
        QPixmap pixmap;
        QString error;
    };

    using ImageCallback = std::function<void(const ImageResult &)>;

    // 通用图片请求：回调绑定 context 生命周期，context 销毁后请求被取消且不再触发回调。
    // 返回请求 id 供 cancelImage 使用；同一时刻的下载数量受 kMaxParallelImages 限制，
    // 每个任务都有独立的绝对截止时间（imageTimeoutMs），超时会释放并发槽位。
    quint64 requestImage(const QUrl &url, QObject *context, ImageCallback callback);

    void cancelImage(quint64 requestId);

    int imageTimeoutMs() const;
    void setImageTimeoutMs(int milliseconds);

    void loadFonts(); // 异步下载并注册 Outfit / Yozai 字体

public slots:
    void loadBanner(bool mobile, bool dark);
    void loadNextBannerImage();

signals:
    void allFontsLoaded(); // 所有字体加载就绪
    void bannerLoading();
    void bannerImageReady(QPixmap image, bool first, bool hasMore);

private:
    explicit ResourceManager(QObject *parent = nullptr);

    struct ImageTask
    {
        QUrl url;
        QPointer<QObject> context;
        ImageCallback callback;
        QPointer<QTimer> deadline;
    };

    static constexpr int kMaxParallelImages = 4;
    static constexpr int kDefaultImageTimeoutMs = 8000;

    void pumpImageQueue();
    void startImageTask(quint64 requestId);
    void finishImageTask(quint64 requestId, QNetworkReply *reply);
    void expireImageTask(quint64 requestId);
    void deliverImageResult(const ImageTask &task, const ImageResult &result);
    static void stopImageDeadline(const ImageTask &task);

    QNetworkAccessManager *m_networkManager;
    QNetworkReply *startBannerRequest(const QUrl &url, bool fresh = false);
    void cancelBannerRequest();
    void requestBannerList();

    QHash<quint64, ImageTask> m_imageTasks;
    QHash<quint64, QPointer<QNetworkReply>> m_activeImageReplies;
    QList<quint64> m_pendingImageIds;
    quint64 m_nextImageRequestId = 0;
    int m_imageTimeoutMs = kDefaultImageTimeoutMs;

    QPointer<QNetworkReply> m_bannerReply;
    QList<QUrl> m_bannerUrls;
    QUrl m_lastBannerUrl;
    QUrl m_bannerListUrl;
    int m_nextBannerIndex = 0;
    quint64 m_bannerGeneration = 0; // 用于忽略旧断点或主题的迟到响应。

};

#endif // RESOURCEMANAGER_H
