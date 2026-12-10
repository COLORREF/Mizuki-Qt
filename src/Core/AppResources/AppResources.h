#ifndef MIZUKI_QT_APPRESOURCES_H
#define MIZUKI_QT_APPRESOURCES_H
#include "AppResourceTypes.h"
#include "Core/Home/HomeTypes.h"
#include "Core/ResourcePath.h"
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QObject>
#include <QPixmap>
#include <QPointer>

// 应用级资源单例：解析配置、注册字体并持有数据，独立于窗口生命周期。
class AppResources : public QObject
{
    Q_OBJECT

public:
    static AppResources &instance();

    AppResources(const AppResources &) = delete;

    AppResources &operator=(const AppResources &) = delete;

    void initialize(const QUrl &baseUrl = ResourcePath::resolveServerUrl(QString()));

    [[nodiscard]] bool isReady() const { return _ready; }

    [[nodiscard]] const Home::HomeData &home() const { return _home; }

    [[nodiscard]] const QList<QUrl> &bannerImages(bool mobile, bool dark) const;

    [[nodiscard]] QUrl resourceUrl(const QUrl &url) const { return _baseUrl.resolved(url); }

    QNetworkReply *requestImage(const QUrl &url, QObject *requester, int timeoutMs = 10000);

signals:
    void ready();

    void failed(const QString &message);

    void imageReady(QObject *requester, const QUrl &url, const QPixmap &image);

private:
    AppResources();

    void fail(const QString &error);

    void applyConfig(ResourcePath::Server::ConfigId id, const QJsonDocument &json);

    void loadFonts();

    void finishInitialization();

private slots:
    void onResourceFinished(QNetworkReply *request, const QByteArray &bytes, const QString &error);

private:
    struct ImageRequest
    {
        QPointer<QObject> requester;
        QUrl url;
    };

    QHash<QNetworkReply *, ResourcePath::Server::ConfigId> _configRequests;
    QHash<QNetworkReply *, QString> _fontRequests;
    QHash<QNetworkReply *, ImageRequest> _imageRequests;
    Home::HomeData _home;
    BannerSources _banner;
    QUrl _baseUrl;
    QJsonArray _fonts;
    bool _loading = false;
    bool _ready = false;
};

#endif // MIZUKI_QT_APPRESOURCES_H
