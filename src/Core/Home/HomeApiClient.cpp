#include "HomeApiClient.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

#include "Core/ResourcePath.h"

HomeApiClient::HomeApiClient(QObject *parent)
    : QObject(parent), _manager(new QNetworkAccessManager(this)),
      _baseUrl(ResourcePath::resolveServerUrl(QString()))
{
}

QUrl HomeApiClient::baseUrl() const
{
    return _baseUrl;
}

void HomeApiClient::setBaseUrl(const QUrl &url)
{
    _baseUrl = url;
}

int HomeApiClient::timeoutMs() const
{
    return _timeoutMs;
}

void HomeApiClient::setTimeoutMs(int milliseconds)
{
    _timeoutMs = qMax(1, milliseconds);
}

HomeApiClient::RequestId HomeApiClient::fetchHome()
{
    return start(_baseUrl.resolved(QUrl(ResourcePath::Server::apiHome())), Home::Channel::Home);
}

HomeApiClient::RequestId HomeApiClient::fetchPosts(const Home::PostsQuery &query)
{
    QUrl url = _baseUrl.resolved(QUrl(ResourcePath::Server::apiPosts()));
    url.setQuery(query.toQueryString());
    return start(url, Home::Channel::Posts);
}

HomeApiClient::RequestId HomeApiClient::fetchCalendar(const QString &month)
{
    QUrl url = _baseUrl.resolved(QUrl(ResourcePath::Server::apiCalendar()));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("month"), month);
    url.setQuery(query);
    return start(url, Home::Channel::Calendar);
}

HomeApiClient::RequestId HomeApiClient::start(const QUrl &url, Home::Channel channel)
{
    const RequestId id = _nextId++;
    QNetworkRequest request(url);
    request.setTransferTimeout(_timeoutMs);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Mizuki-Qt"));

    QNetworkReply *reply = _manager->get(request);
    _requests.insert(reply, id);
    _channels.insert(id, channel);

    // 传输层 timeout 只是“空闲超时”，这里再加一个绝对截止时间，保证慢速滴流也能结束。
    auto *deadline = new QTimer(this);
    deadline->setSingleShot(true);
    connect(deadline, &QTimer::timeout, this, [this, id] { expire(id); });
    deadline->start(_timeoutMs);
    _deadlines.insert(id, deadline);

    connect(reply, &QNetworkReply::finished, this, [this, reply] { finish(reply); });
    return id;
}

void HomeApiClient::cancel(RequestId id)
{
    if (auto *deadline = _deadlines.take(id))
        deadline->deleteLater();
    const auto reply = _requests.key(id, nullptr);
    if (!reply)
        return;
    // 先从映射中移除，finished 回调据此识别“已取消”并静默丢弃
    _requests.remove(reply);
    _channels.remove(id);
    reply->abort();
    reply->deleteLater();
}

void HomeApiClient::expire(RequestId id)
{
    const auto reply = _requests.key(id, nullptr);
    if (!reply)
        return;
    if (auto *deadline = _deadlines.take(id))
        deadline->deleteLater();
    const Home::Channel channel = _channels.take(id);
    _requests.remove(reply);
    reply->abort();
    reply->deleteLater();
    emit requestFailed(id, channel, QStringLiteral("请求超时（%1 秒）").arg(qMax(1, _timeoutMs / 1000)));
}

void HomeApiClient::finish(QNetworkReply *reply)
{
    const RequestId id = _requests.take(reply);
    const bool canceled = id == 0;
    const Home::Channel channel = canceled ? Home::Channel::Home : _channels.take(id);
    if (!canceled)
    {
        if (auto *deadline = _deadlines.take(id))
            deadline->deleteLater();
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError replyError = reply->error();
    const QByteArray body = reply->readAll();
    const QString networkError = reply->errorString();
    reply->deleteLater();

    if (canceled)
        return;

    if (status != 200)
    {
        QString detail;
        QString code;
        QString message;
        const bool hasEnvelope = Home::parseError(body, &code, &message);
        if (hasEnvelope && !message.isEmpty())
            detail = message;
        else if (replyError == QNetworkReply::OperationCanceledError && status == 0)
            detail = QStringLiteral("请求超时（%1 秒）").arg(qMax(1, _timeoutMs / 1000));
        else
            detail = QStringLiteral("请求失败（HTTP %1）：%2").arg(status).arg(networkError);
        emit requestFailed(id, channel, detail);
        return;
    }

    QString error;
    switch (channel)
    {
        case Home::Channel::Home:
        {
            Home::HomeData data;
            if (Home::parseHome(body, &data, &error))
                emit homeReady(id, data);
            else
                emit requestFailed(id, channel, error);
            return;
        }
        case Home::Channel::Posts:
        {
            Home::PageResult page;
            if (Home::parsePosts(body, &page, &error))
                emit postsReady(id, page);
            else
                emit requestFailed(id, channel, error);
            return;
        }
        case Home::Channel::Calendar:
        {
            Home::CalendarData calendar;
            if (Home::parseCalendar(body, &calendar, &error))
                emit calendarReady(id, calendar);
            else
                emit requestFailed(id, channel, error);
            return;
        }
    }
}
