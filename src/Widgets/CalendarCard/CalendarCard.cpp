#include "Core/UiFont.h"
#include "CalendarCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Core/Paltette/Palette.h"
#include "Core/Theme/ThemeModeController.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <functional>

namespace {
class MonthArrowButton : public QPushButton
{
public:
    MonthArrowButton(bool previous, QWidget *parent) : QPushButton(parent), _previous(previous) {}
protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPushButton::paintEvent(event);
        QPainter painter(this);
        painter.translate(width() / 2.0, height() / 2.0);
        SvgIcon::paint(painter, _previous ? SvgIcon::Kind::ChevronLeft : SvgIcon::Kind::Chevron, QRectF(-10, -10, 20, 20),
                         Palette::instance()[ColorRole::OnSurfaceVariant]);
    }
private:
    bool _previous;
};
}

// 只负责本地月份网格与日期高亮；月份数据由 CalendarCard 注入。
class CalendarView : public QWidget
{
public:
    explicit CalendarView(QWidget *parent)
        : QWidget(parent), _today(QDate::currentDate())
    {
        _month = QDate(_today.year(), _today.month(), 1);
        setFont(UiFont::make(14));
        _layout = new QVBoxLayout(this);
        _layout->setContentsMargins(0, 0, 0, 0);
        _layout->setSpacing(8);
        auto *bar = new QHBoxLayout;
        bar->setSpacing(4);
        auto *previous = new MonthArrowButton(true, this);
        auto *next = new MonthArrowButton(false, this);
        _title = new QPushButton(this);
        QPushButton *buttons[] = {previous, _title, next};
        for (QPushButton *button : buttons) {
            button->setCursor(Qt::PointingHandCursor);
            button->setFixedHeight(32);
            bar->addWidget(button, button == _title ? 1 : 0);
        }
        previous->setFixedWidth(32); next->setFixedWidth(32);
        previous->setAccessibleName(QStringLiteral("上个月"));
        next->setAccessibleName(QStringLiteral("下个月"));
        _title->setToolTip(QStringLiteral("回到本月"));
        _layout->addLayout(bar);
        _grid = new QGridLayout;
        _grid->setSpacing(4);
        for (int column = 0; column < 7; ++column) _grid->setColumnStretch(column, 1);
        _layout->addLayout(_grid);
        connect(previous, &QPushButton::clicked, this, [this] { goToMonth(_month.addMonths(-1)); });
        connect(next, &QPushButton::clicked, this, [this] { goToMonth(_month.addMonths(1)); });
        connect(_title, &QPushButton::clicked, this, [this] { goToMonth(_today); });
        connect(&Palette::instance(), &Palette::appColorChange, this, &CalendarView::updateColors);
        rebuild();
    }

    // 用户切月时回调；程序化 setMonth 不触发。
    std::function<void(const QDate &)> monthChanged;

    void setMonth(const QDate &month)
    {
        const QDate normalized(month.year(), month.month(), 1);
        if (!normalized.isValid() || normalized == _month) return;
        _month = normalized;
        rebuild();
    }
    void setPostDates(const QSet<QDate> &dates)
    {
        if (dates == _dates) return;
        _dates = dates;
        rebuild();
    }
    void setToday(const QDate &today)
    {
        if (!today.isValid() || today == _today) return;
        _today = today;
        rebuild();
    }
    QDate month() const { return _month; }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        updateCellSizes();
    }
private:
    void goToMonth(const QDate &month)
    {
        const QDate normalized(month.year(), month.month(), 1);
        if (!normalized.isValid()) return;
        _month = normalized;
        rebuild();
        if (monthChanged) monthChanged(_month);
    }
    void updateCellSizes()
    {
        const int side = qMax(1, (width() - 24) / 7);
        for (auto *day : _days) day->setFixedHeight(side);
    }
    void rebuild()
    {
        while (auto *item = _grid->takeAt(0)) { delete item->widget(); delete item; }
        _days.clear();
        _title->setText(QStringLiteral("%1年%2月").arg(_month.year()).arg(_month.month()));
        const QStringList weekdays = {"周一", "周二", "周三", "周四", "周五", "周六", "周日"};
        for (int column = 0; column < 7; ++column) {
            auto *label = new QLabel(weekdays[column], this);
            label->setFont(UiFont::make(12));
            label->setAlignment(Qt::AlignCenter);
            label->setObjectName("weekday");
            label->setFixedHeight(18);
            _grid->addWidget(label, 0, column);
        }
        const int leading = _month.dayOfWeek() - 1;
        for (int number = 1; number <= _month.daysInMonth(); ++number) {
            const QDate date = _month.addDays(number - 1);
            auto *day = new QPushButton(QString::number(number), this);
            day->setFont(UiFont::make(14));
            day->setObjectName("day");
            day->setProperty("today", date == _today);
            day->setProperty("hasPosts", _dates.contains(date));
            day->setEnabled(_dates.contains(date));
            day->setCheckable(true);
            day->setAutoExclusive(true);
            day->setMinimumWidth(0);
            day->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            day->setToolTip(date.toString("yyyy-MM-dd"));
            day->setCursor(_dates.contains(date) ? Qt::PointingHandCursor : Qt::ArrowCursor);
            const int index = leading + number - 1;
            _grid->addWidget(day, 1 + index / 7, index % 7);
            _days.append(day);
        }
        updateCellSizes();
        updateColors();
        updateGeometry();
    }
    void updateColors()
    {
        auto &colors = Palette::instance();
        const auto css = [&colors](ColorRole role) { return colors[role].name(); };
        QColor tint = colors[ColorRole::Primary];
        tint.setAlphaF(0.12);
        QColor hover = colors[ColorRole::Primary];
        hover.setAlphaF(0.20);
        const auto rgba = [](QColor color) {
            return QString("rgba(%1,%2,%3,%4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha());
        };
        QColor disabledText = colors[ColorRole::OnSurfaceVariant];
        disabledText.setAlphaF(0.55);
        setStyleSheet(QString(
            "QPushButton {border:0; border-radius:8px; background:transparent; color:%1; font:600 14px 'Outfit','Yozai Medium';}"
            "QPushButton:hover {background:%2;} QPushButton:pressed {background:%3;}"
            "QPushButton:focus {border:2px solid %4;}"
            "QLabel#weekday {color:%5; font:12px 'Outfit','Yozai Medium';}"
            "QPushButton#day {font-weight:400; color:%5;}"
            "QPushButton#day[hasPosts=true] {background:%6; color:%1; font-weight:600;}"
            "QPushButton#day[hasPosts=true]:hover {background:%7;}"
            "QPushButton#day[today=true] {background:%4; color:%8; font-weight:700;}"
            "QPushButton#day[today=true]:hover {background:%4;}"
            "QPushButton#day:checked {border:2px solid %9;}"
            "QPushButton#day:disabled {color:%10;}"
        ).arg(css(ColorRole::OnSurface), css(ColorRole::BtnPlainBgHover), css(ColorRole::BtnPlainBgActive),
              css(ColorRole::Primary), css(ColorRole::OnSurfaceVariant), rgba(tint), rgba(hover),
              css(ColorRole::OnPrimary), css(ColorRole::Outline), rgba(disabledText)));
    }
    QSet<QDate> _dates;
    QDate _month;
    QDate _today;
    QVBoxLayout *_layout;
    QGridLayout *_grid;
    QPushButton *_title;
    QList<QPushButton *> _days;
};

CalendarCard::CalendarCard(QWidget *parent)
    : SidebarCard(QStringLiteral("日历"), parent), _view(new CalendarView(this))
{
    _view->monthChanged = [this](const QDate &month) {
        emit monthChanged(month.year(), month.month());
    };
    contentLayout->setSpacing(8);
    contentLayout->addWidget(_view);

    connect(&Palette::instance(), &Palette::appColorChange, this, &CalendarCard::updateErrorColors);
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange,
            this, &CalendarCard::updateErrorColors);
}

void CalendarCard::setMonth(const QDate &month) { _view->setMonth(month); }

void CalendarCard::setPostDates(const QSet<QDate> &dates) { _view->setPostDates(dates); }

void CalendarCard::setDays(const QList<QDate> &days)
{
    QSet<QDate> dates;
    for (const auto &day : days) dates.insert(day);
    _view->setPostDates(dates);
}

void CalendarCard::setToday(const QDate &today) { _view->setToday(today); }

QDate CalendarCard::month() const { return _view->month(); }

void CalendarCard::buildErrorRow()
{
    // 错误行位于网格下方：只在出错时创建，成功刷新后整体移除，不参与日历重建。
    _errorRow = new QWidget(this);
    _errorRow->setObjectName(QStringLiteral("calendarErrorRow"));
    auto *errorLayout = new QHBoxLayout(_errorRow);
    errorLayout->setContentsMargins(0, 0, 0, 0);
    errorLayout->setSpacing(8);
    _errorLabel = new QLabel(_errorRow);
    _errorLabel->setFont(UiFont::make(14));
    _errorLabel->setWordWrap(true);
    _errorLabel->setMinimumWidth(0);
    _errorLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    errorLayout->addWidget(_errorLabel, 1);
    _retryButton = new CardButton(SvgIcon::Kind::Update, QStringLiteral("重试"),
                                  CardButton::Style::TonalText, 32, _errorRow);
    errorLayout->addWidget(_retryButton, 0, Qt::AlignRight | Qt::AlignVCenter);
    connect(_retryButton, &QAbstractButton::clicked, this, &CalendarCard::retryRequested);
    contentLayout->addWidget(_errorRow);
    updateErrorColors();
}

void CalendarCard::setError(const QString &message)
{
    if (!_errorRow)
        buildErrorRow();
    _hasError = true;
    _errorLabel->setText(message);
    _errorRow->setVisible(true);
    updateGeometry();
}

void CalendarCard::clearError()
{
    if (!_hasError)
        return;
    _hasError = false;
    // 重试点击会立刻进入加载态并收起错误；不能在按钮自身的 clicked 信号里同步析构错误行，
    // 所以先脱离卡片树（页面查找即以不存在为准），再交给事件循环删除。
    if (_errorRow)
    {
        _errorRow->hide();
        _errorRow->setParent(nullptr);
        _errorRow->deleteLater();
        _errorRow = nullptr;
        _errorLabel = nullptr;
        _retryButton = nullptr;
    }
    updateGeometry();
}

bool CalendarCard::hasError() const
{
    return _hasError;
}

void CalendarCard::updateErrorColors()
{
    if (!_errorLabel)
        return;
    QPalette palette = _errorLabel->palette();
    palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
    _errorLabel->setPalette(palette);
}
