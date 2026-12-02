#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include <QObject>
#include <QPixmap>
#include <QList>

class QNetworkAccessManager;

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

    void loadFonts(); // 异步下载并注册 Outfit / Yozai 字体

public slots:
    void loadBanner(bool mobile, bool dark);
    void loadAvatar();    // 异步请求头像图片，失败时自动回退到本地资源

signals:
    void allFontsLoaded(); // 所有字体加载就绪
    void bannerReady(QList<QPixmap> images);
    void avatarReady(QPixmap pixmap);    // 头像加载完成（成功或回退都会发射）

private:
    explicit ResourceManager(QObject *parent = nullptr);

    void onAvatarReplyFinished(); // 头像请求回调

    QNetworkAccessManager *m_networkManager;
    quint64 m_bannerGeneration = 0; // 用于忽略旧断点或主题的迟到响应。

};

#endif // RESOURCEMANAGER_H
