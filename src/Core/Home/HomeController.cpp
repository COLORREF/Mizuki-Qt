#include "HomeController.h"

HomeController::HomeController(HomeApiClient *api, QObject *parent)
    : QObject(parent), _api(api)
{
    // 控制器拥有未挂父对象的客户端：析构顺序是“先 cancelAll，再销毁子对象”，
    // 页面层因此不需要在析构里手工取消请求。
    if (_api && _api->parent() == nullptr)
        _api->setParent(this);

    if (_api)
    {
        connect(_api, &HomeApiClient::homeReady, this, &HomeController::handleHomeReady);
        connect(_api, &HomeApiClient::postsReady, this, &HomeController::handlePostsReady);
        connect(_api, &HomeApiClient::calendarReady, this, &HomeController::handleCalendarReady);
        connect(_api, &HomeApiClient::requestFailed, this, &HomeController::handleFailed);
    }
}

HomeController::~HomeController()
{
    cancelAll();
}

void HomeController::start()
{
    if (_started)
        return;
    _started = true;
    loadHome();
}

void HomeController::refresh()
{
    loadHome();
    // 有筛选时首页响应不会覆盖列表，刷新要单独重取当前筛选的第 1 页
    if (!_selectedCategoryId.isEmpty())
        loadPosts(1, true);
}

void HomeController::retry()
{
    if (!_homeError.isEmpty())
        retry(Home::Channel::Home);
    if (!_postsError.isEmpty())
        retry(Home::Channel::Posts);
    if (!_calendarError.isEmpty())
        retry(Home::Channel::Calendar);
}

void HomeController::retry(Home::Channel channel)
{
    switch (channel)
    {
        case Home::Channel::Home:
            loadHome();
            return;
        case Home::Channel::Posts:
            // 重试失败的那一次请求（页号 + 筛选 + 追加/替换语义），而不是最近成功的一页
            if (_hasFailedPosts && _failedPosts.categoryId == _selectedCategoryId)
                issuePosts(_failedPosts, _failedPostsReplace);
            else
                loadPosts(1, true);
            return;
        case Home::Channel::Calendar:
            loadCalendar(_failedCalendarMonth.isValid() ? _failedCalendarMonth : defaultMonth());
            return;
    }
}

void HomeController::selectCategory(const QString &categoryId)
{
    if (categoryId == _selectedCategoryId && _postsError.isEmpty())
        return;
    _selectedCategoryId = categoryId;
    loadPosts(1, true);
}

void HomeController::loadMore()
{
    if (_postsLoading || !_hasMore || _resyncing)
        return;
    loadPosts(_loadedPage + 1, false);
}

void HomeController::selectMonth(const QDate &month)
{
    const QDate normalized(month.year(), month.month(), 1);
    if (!normalized.isValid())
        return;
    if (normalized == _calendarMonth && _calendarError.isEmpty() && !_calendarLoading)
        return;
    loadCalendar(normalized);
}

bool HomeController::isLoading(Home::Channel channel) const
{
    switch (channel)
    {
        case Home::Channel::Home:
            return _homeLoading;
        case Home::Channel::Posts:
            return _postsLoading;
        case Home::Channel::Calendar:
            return _calendarLoading;
    }
    return false;
}

QString HomeController::error(Home::Channel channel) const
{
    switch (channel)
    {
        case Home::Channel::Home:
            return _homeError;
        case Home::Channel::Posts:
            return _postsError;
        case Home::Channel::Calendar:
            return _calendarError;
    }
    return {};
}

QDate HomeController::defaultMonth() const
{
    if (_home.today.isValid())
        return _home.today;
    return QDate::currentDate();
}

void HomeController::loadHome()
{
    if (!_api)
        return;
    if (_homeRequest != 0)
        _api->cancel(_homeRequest);
    _homeRequest = _api->fetchHome();
    setError(Home::Channel::Home, QString());
    setLoading(Home::Channel::Home, true);
}

void HomeController::loadPosts(int page, bool replace)
{
    Home::PostsQuery query;
    query.page = qMax(1, page);
    query.pageSize = kPageSize;
    query.categoryId = _selectedCategoryId;
    issuePosts(query, replace);
}

void HomeController::issuePosts(const Home::PostsQuery &query, bool replace)
{
    if (!_api)
        return;
    if (_activePosts.id != 0)
        _api->cancel(_activePosts.id);
    _activePosts.query = query;
    _activePosts.replace = replace;
    _activePosts.id = _api->fetchPosts(query);
    _hasFailedPosts = false;
    setError(Home::Channel::Posts, QString());
    setLoading(Home::Channel::Posts, true);
}

void HomeController::loadCalendar(const QDate &month)
{
    if (!_api)
        return;
    if (_calendarRequest != 0)
        _api->cancel(_calendarRequest);
    _calendarMonth = QDate(month.year(), month.month(), 1);
    _calendarRequest = _api->fetchCalendar(_calendarMonth.toString(QStringLiteral("yyyy-MM")));
    setError(Home::Channel::Calendar, QString());
    setLoading(Home::Channel::Calendar, true);
}

void HomeController::applyPage(const Home::PageResult &page, bool replace)
{
    _loadedPage = page.page;
    _hasMore = page.hasMore;
    _total = page.total;
    if (replace)
    {
        _shownIds.clear();
        for (const auto &item : page.items)
            _shownIds.insert(item.id);
        _posts = page;
        emit postsReplaced(_posts);
        return;
    }

    // 分页追加：按 id 去重，重复响应不会产生重复卡片；控制器保存累计列表
    QVector<Home::PostSummary> fresh;
    fresh.reserve(page.items.size());
    for (const auto &item : page.items)
    {
        if (_shownIds.contains(item.id))
            continue;
        _shownIds.insert(item.id);
        fresh.append(item);
    }
    _posts.page = page.page;
    _posts.pageSize = page.pageSize;
    _posts.hasMore = page.hasMore;
    _posts.total = page.total;
    _posts.items.append(fresh);
    emit postsAppended(fresh, page.hasMore, page.total);
}

void HomeController::resetPostsState()
{
    // 只重置分页状态，保留旧列表直到同版本的新结果到达
    _shownIds.clear();
    _loadedPage = 0;
    _hasMore = false;
}

void HomeController::cancelAll()
{
    if (!_api)
        return;
    if (_homeRequest != 0)
        _api->cancel(_homeRequest);
    if (_activePosts.id != 0)
        _api->cancel(_activePosts.id);
    if (_calendarRequest != 0)
        _api->cancel(_calendarRequest);
    _homeRequest = 0;
    _activePosts.id = 0;
    _calendarRequest = 0;
}

void HomeController::resync()
{
    if (_resyncing)
        return;
    // 内容版本已经变化：丢弃旧版本结果，重新拉首页；
    // 首页响应会带来同版本的目录和第 1 页，再按当前筛选决定是否补一次列表请求。
    _resyncing = true;
    _hasFailedPosts = false;
    loadHome();
}

void HomeController::setLoading(Home::Channel channel, bool loading)
{
    bool *target = nullptr;
    switch (channel)
    {
        case Home::Channel::Home:
            target = &_homeLoading;
            break;
        case Home::Channel::Posts:
            target = &_postsLoading;
            break;
        case Home::Channel::Calendar:
            target = &_calendarLoading;
            break;
    }
    if (!target || *target == loading)
        return;
    *target = loading;
    emit loadingChanged(channel, loading);
}

void HomeController::setError(Home::Channel channel, const QString &message)
{
    QString *target = nullptr;
    switch (channel)
    {
        case Home::Channel::Home:
            target = &_homeError;
            break;
        case Home::Channel::Posts:
            target = &_postsError;
            break;
        case Home::Channel::Calendar:
            target = &_calendarError;
            break;
    }
    if (!target || *target == message)
        return;
    *target = message;
    emit errorChanged(channel, message);
}

void HomeController::handleHomeReady(quint64 id, const Home::HomeData &data)
{
    if (id != _homeRequest)
        return;
    _homeRequest = 0;
    setLoading(Home::Channel::Home, false);
    _resyncing = false;

    const bool revisionChanged = !_revision.isEmpty() && _revision != data.revision;
    _revision = data.revision;
    _home = data;

    // 目录变化后，已选分类若消失则回到“全部”
    if (!_selectedCategoryId.isEmpty() && !_home.hasCategory(_selectedCategoryId))
    {
        _selectedCategoryId.clear();
        if (_activePosts.id != 0)
        {
            _api->cancel(_activePosts.id);
            _activePosts.id = 0;
            setLoading(Home::Channel::Posts, false);
        }
        _hasFailedPosts = false;
    }

    emit homeLoaded(_home);

    if (revisionChanged)
    {
        // 跨版本：丢弃进行中的旧列表/日历请求，按当前筛选重新取第 1 页
        if (_activePosts.id != 0)
        {
            _api->cancel(_activePosts.id);
            _activePosts.id = 0;
            setLoading(Home::Channel::Posts, false);
        }
        _hasFailedPosts = false;
        setError(Home::Channel::Posts, QString());
        resetPostsState();
        if (_selectedCategoryId.isEmpty())
            applyPage(_home.posts, true);
        else
            loadPosts(1, true);
        loadCalendar(_calendarMonth.isValid() ? _calendarMonth : defaultMonth());
        return;
    }

    // 首页自带第 1 页列表：仅在没有筛选、也没有更晚的列表请求时才应用。
    // 晚到的首页响应不能把用户已经选中的分类筛选重置回“全部”。
    if (_selectedCategoryId.isEmpty() && _activePosts.id == 0)
    {
        applyPage(_home.posts, true);
        // 首页第 1 页已成为当前列表，旧查询遗留的错误与失败记录不再有意义；
        // 若首页自带页不可用则不会走到这里，仍保留原有错误供重试。
        _hasFailedPosts = false;
        setError(Home::Channel::Posts, QString());
    }

    loadCalendar(_calendarMonth.isValid() ? _calendarMonth : defaultMonth());
}

void HomeController::handlePostsReady(quint64 id, const Home::PageResult &page)
{
    if (_activePosts.id == 0 || id != _activePosts.id)
        return;
    const PostsRequest request = _activePosts;
    _activePosts = {};
    setLoading(Home::Channel::Posts, false);

    if (page.categoryId != _selectedCategoryId)
        return;

    if (!_revision.isEmpty() && page.revision != _revision)
    {
        resync();
        return;
    }
    applyPage(page, request.replace);
}

void HomeController::handleCalendarReady(quint64 id, const Home::CalendarData &calendar)
{
    if (id != _calendarRequest)
        return;
    _calendarRequest = 0;
    setLoading(Home::Channel::Calendar, false);
    if (!_revision.isEmpty() && calendar.revision != _revision)
    {
        resync();
        return;
    }
    _calendar = calendar;
    const QDate month = calendar.monthDate();
    if (month.isValid())
        _calendarMonth = month;
    emit calendarLoaded(_calendar);
}

void HomeController::handleFailed(quint64 id, Home::Channel channel, const QString &message)
{
    const bool current = channel == Home::Channel::Home     ? id == _homeRequest
                         : channel == Home::Channel::Posts  ? (_activePosts.id != 0 && id == _activePosts.id)
                                                            : id == _calendarRequest;
    if (!current)
        return;

    if (channel == Home::Channel::Home)
    {
        _homeRequest = 0;
        _resyncing = false;
    }
    else if (channel == Home::Channel::Posts)
    {
        _failedPosts = _activePosts.query;
        _failedPostsReplace = _activePosts.replace;
        _hasFailedPosts = true;
        _activePosts = {};
    }
    else
    {
        _failedCalendarMonth = _calendarMonth;
        _calendarRequest = 0;
    }
    setLoading(channel, false);
    setError(channel, message);
}
