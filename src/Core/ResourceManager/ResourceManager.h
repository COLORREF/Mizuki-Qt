#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include <QObject>
#include <QPixmap>
#include <QList>
#include <QPointer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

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

    void loadDemoMusicCover(); // TODO: 音乐播放器 UI 原型临时封面请求。
    void loadDemoPostCover(); // TODO: 文章 UI 原型临时封面请求。
    void loadFonts(); // 异步下载并注册 Outfit / Yozai 字体

public slots:
    void loadBanner(bool mobile, bool dark);
    void loadNextBannerImage();
    void loadAvatar();    // 异步请求头像图片，失败时保留当前显示

signals:
    void demoMusicCoverReady(QPixmap image);
    void demoPostCoverReady(QPixmap image);
    void allFontsLoaded(); // 所有字体加载就绪
    void bannerLoading();
    void bannerImageReady(QPixmap image, bool first, bool hasMore);
    void avatarReady(QPixmap pixmap);    // 头像加载完成（成功后发射）

private:
    explicit ResourceManager(QObject *parent = nullptr);

    void onAvatarReplyFinished(); // 头像请求回调

    QNetworkAccessManager *m_networkManager;
    QNetworkReply *startBannerRequest(const QUrl &url, bool fresh = false);
    void cancelBannerRequest();
    void requestBannerList();

    QPointer<QNetworkReply> m_bannerReply;
    QList<QUrl> m_bannerUrls;
    QUrl m_lastBannerUrl;
    QUrl m_bannerListUrl;
    int m_nextBannerIndex = 0;
    quint64 m_bannerGeneration = 0; // 用于忽略旧断点或主题的迟到响应。

};

#endif // RESOURCEMANAGER_H
