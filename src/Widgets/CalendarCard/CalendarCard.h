#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QDate>
#include <QList>
#include <QSet>

class CalendarView;
class CardButton;
class QLabel;

// 文章日期由页面传入；切月只改变本地展示并发出 monthChanged，
// 由页面决定是否请求该月数据。程序化 setMonth 不会发出信号。
class CalendarCard : public SidebarCard
{
    Q_OBJECT
public:
    explicit CalendarCard(QWidget *parent = nullptr);

    void setMonth(const QDate &month);
    void setPostDates(const QSet<QDate> &dates);
    void setDays(const QList<QDate> &days);
    void setToday(const QDate &today);
    QDate month() const;

    // 错误行独立于日历网格：只切换提示与重试入口，不改变当前月份和日期高亮。
    void setError(const QString &message);
    void clearError();
    bool hasError() const;

signals:
    void monthChanged(int year, int month);
    void retryRequested();

private:
    void buildErrorRow();
    void updateErrorColors();

    CalendarView *_view;
    QWidget *_errorRow = nullptr;
    QLabel *_errorLabel = nullptr;
    CardButton *_retryButton = nullptr;
    bool _hasError = false; // 卡片可能被页面整体隐藏，不能用错误行可见性代替状态。
};
