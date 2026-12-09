//
// 首页只读 API 客户端
//
// 只负责“发请求 / 解析 / 取消”，不做状态编排：每个请求有自增 id，
// 结果与失败都带上 id，由 HomeController 判定是否过期。
//

#ifndef MIZUKI_QT_HOMEAPICLIENT_H
#define MIZUKI_QT_HOMEAPICLIENT_H

#include <QHash>
#include <QObject>
#include <QUrl>

#include "HomeTypes.h"

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

class HomeApiClient : public QObject
{
    Q_OBJECT

public:
    using RequestId = quint64;

    explicit HomeApiClient(QObject *parent = nullptr);

    QUrl baseUrl() const;
    void setBaseUrl(const QUrl &url);

    int timeoutMs() const;
    void setTimeoutMs(int milliseconds);

    // 虚函数只为测试替身留出替换点，生产实现即下方默认实现。
    virtual RequestId fetchHome();
    virtual RequestId fetchPosts(const Home::PostsQuery &query);
    virtual RequestId fetchCalendar(const QString &month);

    // 主动取消：用于筛选切换、切月、页面销毁
    virtual void cancel(RequestId id);

signals:
    void homeReady(quint64 id, const Home::HomeData &data);
    void postsReady(quint64 id, const Home::PageResult &page);
    void calendarReady(quint64 id, const Home::CalendarData &calendar);
    void requestFailed(quint64 id, Home::Channel channel, const QString &message);

private:
    RequestId start(const QUrl &url, Home::Channel channel);
    void finish(QNetworkReply *reply);
    void expire(RequestId id);

    QNetworkAccessManager *_manager;
    QUrl _baseUrl;
    int _timeoutMs = 10000;
    RequestId _nextId = 1;
    QHash<QNetworkReply *, RequestId> _requests;
    QHash<RequestId, Home::Channel> _channels;
    // 每个请求一个绝对截止时间；传输层 timeout 只是空闲超时，不能当整体截止时间用。
    QHash<RequestId, QTimer *> _deadlines;
};

#endif //MIZUKI_QT_HOMEAPICLIENT_H
