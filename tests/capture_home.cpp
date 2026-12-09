//
// 断点截图工具（开发期辅助，非产品功能）
//
// 复用真实首页 Widget 与后端数据，在离屏/无头环境下按内容区真实视口宽度整页 grab() 出图，
// 覆盖浅色/深色/自定义色相，以及加载中与后端失败两种状态。
// 用法：capture_home <输出目录> [--loading]
//   默认：等待数据就绪后按断点整页截图；需要 run/server 的 Django 服务在 localhost:8000 运行。
//   --loading：数据尚未到达时抓取初始加载状态。
//

#include "widget.h"

#include "Core/Defs.h"
#include "Core/Paltette/Palette.h"
#include "Core/Theme/ThemeModeController.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/ScrollArea/ScrollArea.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QPixmap>
#include <QScrollArea>
#include <QThread>
#include <QtDebug>

namespace
{
    constexpr int kWindowHeight = 1100;

    // 打印首页关键控件的内容，确认渲染的是后端数据而不是空态
    // 用 dynamic_cast 收集控件，避免要求控件声明 Q_OBJECT
    template<typename T>
    QList<T *> collect(const QWidget &root)
    {
        QList<T *> found;
        for (QWidget *child : root.findChildren<QWidget *>())
        {
            if (auto *typed = dynamic_cast<T *>(child))
                found.append(typed);
        }
        return found;
    }

    void reportContent(const QWidget &window)
    {
        const auto cards = collect<PostCard>(window);
        qInfo().noquote() << "文章卡片数:" << cards.size();
        for (const PostCard *card : cards)
        {
            const PostCardData &data = card->data();
            qInfo().noquote() << "  -" << data.id << "|" << data.title << "|" << data.category << "|"
                              << data.wordCount << "|cover:" << data.hasCover << "|tags:" << data.tags.size();
        }

        if (const auto *stats = collect<SiteStatsCard>(window).value(0))
        {
            QStringList rows;
            for (const SiteStatsItem &item : stats->items())
                rows << item.label + QStringLiteral("=") + item.value;
            qInfo().noquote() << "统计:" << rows.join(QStringLiteral(", "));
        }
        if (const auto *calendar = collect<CalendarCard>(window).value(0))
            qInfo().noquote() << "日历月份:" << calendar->month().toString(QStringLiteral("yyyy-MM"))
                              << "错误:" << calendar->hasError();
        if (const auto *music = collect<MusicPlayerCard>(window).value(0))
            qInfo().noquote() << "音乐:" << music->track().title << "/" << music->track().artist << "/"
                              << music->track().durationSeconds;
        if (const auto *announcement = collect<AnnouncementCard>(window).value(0))
        {
            qInfo().noquote() << "公告:" << announcement->announcementId();
            for (const auto *button : collect<CardButton>(window))
            {
                if (button->text().isEmpty() || button->isHidden())
                    continue;
                const int needed = button->fontMetrics().horizontalAdvance(button->text()) + 44;
                qInfo().noquote() << "  按钮:" << button->text() << "宽:" << button->width()
                                  << "文字区需:" << needed << "完整可见:" << (button->width() >= needed);
            }
        }
        if (const auto *categories = collect<CategoriesCard>(window).value(0))
            qInfo().noquote() << "分类栏项数:" << categories->items().size();
        if (const auto *tags = collect<TagsCard>(window).value(0))
            qInfo().noquote() << "标签数:" << tags->tags().size();
        if (const auto *bar = collect<CategoryBar>(window).value(0))
            qInfo().noquote() << "顶部分类栏选中:" << bar->selectedCategoryId();
    }

    void pumpEvents(int milliseconds)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < milliseconds)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            QThread::msleep(10);
        }
    }

    // 窗口宽度与内容视口宽度之间存在边框/滚动条差值，按差值把窗口调整到目标视口宽度。
    int applyViewportWidth(QWidget &window, QScrollArea *scroll, int targetWidth)
    {
        const int chrome = window.width() - scroll->viewport()->width();
        window.resize(targetWidth + chrome, kWindowHeight);
        pumpEvents(700);
        if (scroll->viewport()->width() != targetWidth)
        {
            window.resize(window.width() + targetWidth - scroll->viewport()->width(), kWindowHeight);
            pumpEvents(300);
        }
        return scroll->viewport()->width();
    }

    // 整页截图：抓取滚动内容控件本身，覆盖首屏以下（音乐/公告/标签/统计/日历/文章列表末尾）。
    void capturePage(QWidget &window, QScrollArea *scroll, const QString &directory,
                     const QString &prefix, int targetWidth)
    {
        const int actualWidth = applyViewportWidth(window, scroll, targetWidth);
        QWidget *content = scroll->widget();
        if (content == nullptr)
        {
            qWarning().noquote() << "找不到滚动内容控件";
            return;
        }
        const QPixmap shot = content->grab();
        const QString path = QStringLiteral("%1/%2-%3.png").arg(directory, prefix).arg(targetWidth);
        if (shot.isNull() || !shot.save(path))
        {
            qWarning().noquote() << "截图失败:" << path;
            return;
        }
        qInfo().noquote() << "已保存" << path << "视口宽:" << actualWidth << "内容尺寸:"
                          << shot.width() << "x" << shot.height();
    }
} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    const QString outputDir = argc > 1 ? QString::fromLocal8Bit(argv[1])
                                       : QStringLiteral("screenshots");
    const bool loadingMode = argc > 2 && QString::fromLocal8Bit(argv[2]) == QStringLiteral("--loading");
    const bool errorMode = argc > 2 && QString::fromLocal8Bit(argv[2]) == QStringLiteral("--error");
    const bool calendarErrorMode =
        argc > 2 && QString::fromLocal8Bit(argv[2]) == QStringLiteral("--calendar-error");
    QDir().mkpath(outputDir);

    Widget window;
    window.resize(1600, kWindowHeight);
    window.show();

    // Widget 本身继承自 BasicFramework(ScrollArea)，内容视口即窗口的 viewport()。
    auto *scroll = static_cast<QScrollArea *>(&window);
    if (scroll->widget() == nullptr)
    {
        qWarning().noquote() << "滚动内容尚未创建";
        return 1;
    }

    if (loadingMode)
    {
        // 配合故意变慢的后端：字体/UI 已就绪，首页数据仍在路上。
        pumpEvents(1500);
        capturePage(window, scroll, outputDir, QStringLiteral("state-loading"), 1280);
        capturePage(window, scroll, outputDir, QStringLiteral("state-loading"), 375);
        return 0;
    }

    if (errorMode)
    {
        // 后端不可用：等待首页与文章请求失败，截取错误提示与重试入口。
        pumpEvents(6000);
        reportContent(window);
        capturePage(window, scroll, outputDir, QStringLiteral("state-error"), 1280);
        capturePage(window, scroll, outputDir, QStringLiteral("state-error"), 375);
        return 0;
    }

    if (calendarErrorMode)
    {
        // 首页成功、日历失败：局部错误与独立重试入口。
        pumpEvents(6000);
        reportContent(window);
        capturePage(window, scroll, outputDir, QStringLiteral("state-calendar-error"), 1280);
        return 0;
    }


    // 等字体、首页数据、封面与 Banner 就绪
    pumpEvents(7000);
    reportContent(window);

    const QList<int> breakpoints = {375, 767, 768, 1023, 1024, 1279, 1280, 1600};

    // 浅色主题：走 ThemeModeController，控件按 appThemeChange 重新着色
    ThemeModeController::controller().setAppTheme(Theme::Light);
    pumpEvents(2500);
    for (int width : breakpoints)
        capturePage(window, scroll, outputDir, QStringLiteral("home-light"), width);

    // 深色主题
    ThemeModeController::controller().setAppTheme(Theme::Dark);
    pumpEvents(2500);
    for (int width : {375, 768, 1024, 1280, 1600})
        capturePage(window, scroll, outputDir, QStringLiteral("home-dark"), width);

    // 自定义色相：走 Palette::setColorGroups，验证 Custom 配色分支
    Palette::instance().setColorGroups(ColorGroups::Custom, 200);
    pumpEvents(1500);
    for (int width : {768, 1280})
        capturePage(window, scroll, outputDir, QStringLiteral("home-hue200"), width);

    return 0;
}
