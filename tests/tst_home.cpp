// 静态 JSON、本地筛选分页与控件更新测试。
#include <QApplication>
#include <QAbstractButton>
#include <QBoxLayout>
#include <QDate>
#include <QImage>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QSvgRenderer>
#include "Core/ResourcePath.h"
#include "Widgets/WaveWidget/WaveWidget.h"
#include "Core/Theme/ThemeModeController.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QSignalSpy>
#include <QSlider>
#include <QLineEdit>
#include <QtTest>

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/Pagination/Pagination.h"
#include "index/ContentWidget.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"

namespace
{
QAbstractButton *findButton(QWidget *root, const QString &text)
{
    const auto buttons = root->findChildren<QAbstractButton *>();
    for (QAbstractButton *button : buttons)
    {
        if (button->text() == text && !button->isHidden())
            return button;
    }
    return nullptr;
}

QAbstractButton *findButtonByAccessibleName(QWidget *root, const QString &name)
{
    const auto buttons = root->findChildren<QAbstractButton *>();
    for (QAbstractButton *button : buttons)
    {
        if (button->accessibleName() == name)
            return button;
    }
    return nullptr;
}

// 比较两帧在指定区域内的像素差异，用来确认“文字真的被画出来了”，而不只是设置了 text()。
bool regionDiffers(const QImage &left, const QImage &right, const QRect &region)
{
    const QRect rect = region.intersected(left.rect()).intersected(right.rect());
    int changed = 0;
    for (int y = rect.top(); y <= rect.bottom(); ++y)
        for (int x = rect.left(); x <= rect.right(); ++x)
            if (left.pixel(x, y) != right.pixel(x, y))
                ++changed;
    return changed > 10;
}
} // namespace

class TestHome : public QObject
{
    Q_OBJECT
private slots:
    void postCardReplacesDataAndKeepsCoverByIdentity();
    void categoryBarEmitsSelectionAndFallsBackToHome();
    void announcementDismissIsSessionScoped();
    void calendarSwitchesMonthsUsingStaticDates();
    void musicCardWithoutTrackDisablesControls();
    void tagsCardKeepsFullListButShowsFooter();
    void statsCardReplacesRows();
    void contentWidgetAppliesBreakpointLayout();
    void cardButtonResizesForDynamicLabels();
    void announcementActionLabelGetsUsableWidth();
    void localFilteringPaginationAndCalendar();
    void paginationAdaptsToContainerAndJumpsToPage();
    void paginationKeepsNumbersAfterChangingPage();
    void wavesMatchShironeBreakpoints();
    void svgWaveAnimationCompatibility();
};

void TestHome::postCardReplacesDataAndKeepsCoverByIdentity()
{
    PostCardData first;
    first.id = QStringLiteral("guide");
    first.title = QStringLiteral("Guide");
    first.hasCover = true;
    first.coverUrl = QUrl(QStringLiteral("http://localhost:8000/Images/Posts/guide/cover.jpeg"));
    PostCard card(first);

    QPixmap cover(8, 8);
    cover.fill(Qt::red);
    card.setCover(cover);

    // 同一篇文章刷新：封面保留
    card.setData(first);
    QCOMPARE(card.data().id, QStringLiteral("guide"));
    QVERIFY(card.data().hasCover);

    // 换一篇文章且没有封面：旧封面必须被清掉
    PostCardData second;
    second.id = QStringLiteral("other");
    second.title = QStringLiteral("Other");
    card.setData(second);
    QCOMPARE(card.data().id, QStringLiteral("other"));
    QVERIFY(!card.data().hasCover);
    QVERIFY(card.data().coverUrl.isEmpty());

    card.clearCover();
    QVERIFY(!card.data().hasCover);
}

void TestHome::categoryBarEmitsSelectionAndFallsBackToHome()
{
    CategoryBar bar;
    QSignalSpy selected(&bar, &CategoryBar::categorySelected);
    QSignalSpy homeRequested(&bar, &CategoryBar::homeRequested);
    bar.setCategories({{QStringLiteral("category-guides"), QStringLiteral("Guides"), 13},
                       {QStringLiteral("category-examples"), QStringLiteral("Examples"), 7}});

    QAbstractButton *guides = findButton(&bar, QStringLiteral("Guides"));
    QVERIFY(guides);
    guides->click();
    QCOMPARE(selected.count(), 1);
    QCOMPARE(selected.first().at(0).toString(), QStringLiteral("category-guides"));
    QCOMPARE(bar.selectedCategoryId(), QStringLiteral("category-guides"));

    bar.setSelectedCategory(QStringLiteral("category-examples"));
    QCOMPARE(bar.selectedCategoryId(), QStringLiteral("category-examples"));

    QAbstractButton *home = findButton(&bar, QStringLiteral("首页"));
    QVERIFY(home);
    home->click();
    QCOMPARE(homeRequested.count(), 1);
    QVERIFY(bar.selectedCategoryId().isEmpty());

    // 分类被删除后回到首页态
    bar.setSelectedCategory(QStringLiteral("category-guides"));
    bar.setCategories({{QStringLiteral("category-examples"), QStringLiteral("Examples"), 7}});
    QVERIFY(bar.selectedCategoryId().isEmpty());
}

void TestHome::announcementDismissIsSessionScoped()
{
    AnnouncementCard card;
    QSignalSpy dismissSpy(&card, &AnnouncementCard::dismissRequested);
    AnnouncementData data;
    data.id = QStringLiteral("welcome");
    data.title = QStringLiteral("公告");
    data.text = QStringLiteral("hi");
    data.enabled = true;
    data.closable = true;
    card.setAnnouncement(data);
    QVERIFY(card.isVisibleTo(&card) || !card.isHidden());

    QAbstractButton *close = findButtonByAccessibleName(&card, QStringLiteral("关闭公告"));
    QVERIFY(close);
    close->click();
    QCOMPARE(dismissSpy.count(), 1);
    QCOMPARE(dismissSpy.first().at(0).toString(), QStringLiteral("welcome"));
    QVERIFY(card.isHidden());

    // 同一条公告再次下发：保持隐藏
    card.setAnnouncement(data);
    QVERIFY(card.isHidden());

    // 新公告：重新显示
    AnnouncementData next = data;
    next.id = QStringLiteral("second");
    card.setAnnouncement(next);
    QVERIFY(!card.isHidden());
}

void TestHome::calendarSwitchesMonthsUsingStaticDates()
{
    CalendarCard card;
    card.setData({{QDate(2026, 12, 19), 2}, {QDate(2027, 1, 3), 1}}, QDate(2026, 12, 9));
    QCOMPARE(card.month(), QDate(2026, 12, 1));
    auto marked = [&card](const QString &date) {
        for (auto *button : card.findChildren<QAbstractButton *>())
            if (button->toolTip() == date) return button->property("hasPosts").toBool();
        return false;
    };
    QVERIFY(marked("2026-12-19"));
    auto *next = findButtonByAccessibleName(&card, QStringLiteral("下个月"));
    QVERIFY(next);
    next->click();
    QCOMPARE(card.month(), QDate(2027, 1, 1));
    QVERIFY(marked("2027-01-03"));
    auto *previous = findButtonByAccessibleName(&card, QStringLiteral("上个月"));
    QVERIFY(previous);
    previous->click();
    QVERIFY(marked("2026-12-19"));
}

void TestHome::musicCardWithoutTrackDisablesControls()
{
    MusicPlayerCard card;
    card.setTrack(MusicTrack{});
    QVERIFY(card.track().title.isEmpty());

    QSlider *progress = nullptr;
    QSlider *volume = nullptr;
    for (QSlider *slider : card.findChildren<QSlider *>())
    {
        if (slider->accessibleName() == QStringLiteral("播放进度"))
            progress = slider;
        else if (slider->accessibleName() == QStringLiteral("音量"))
            volume = slider;
    }
    QVERIFY(progress);
    QVERIFY(volume);
    QVERIFY(!progress->isEnabled());
    QVERIFY(!volume->isEnabled());

    card.setTrack({QStringLiteral("曲目"), QStringLiteral("歌手"), 241});
    QCOMPARE(card.track().durationSeconds, 241);
    QVERIFY(progress->isEnabled());
    QVERIFY(volume->isEnabled());
    QCOMPARE(progress->maximum(), 241);

    // 未知时长：进度不可拖动，但音量仍然可用
    card.setTrack({QStringLiteral("未知时长"), QStringLiteral("歌手"), -1});
    QVERIFY(!progress->isEnabled());
    QVERIFY(volume->isEnabled());
}

void TestHome::tagsCardKeepsFullListButShowsFooter()
{
    TagsCard card({});
    const QList<TagItem> tags = {
        {QStringLiteral("tag-a"), QStringLiteral("a")}, {QStringLiteral("tag-b"), QStringLiteral("b")},
        {QStringLiteral("tag-c"), QStringLiteral("c")}, {QStringLiteral("tag-d"), QStringLiteral("d")},
        {QStringLiteral("tag-e"), QStringLiteral("e")}, {QStringLiteral("tag-f"), QStringLiteral("f")},
        {QStringLiteral("tag-g"), QStringLiteral("g")}, {QStringLiteral("tag-h"), QStringLiteral("h")},
    };
    QSignalSpy activated(&card, &TagsCard::tagActivated);
    QSignalSpy viewAll(&card, &TagsCard::viewAllRequested);
    card.setTags(tags);
    QCOMPARE(card.tags().size(), 8);
    QVERIFY(findButton(&card, QStringLiteral("查看全部标签")) != nullptr);

    // 点击标签必须上报稳定 ID，而不是显示名
    QAbstractButton *chip = findButton(&card, QStringLiteral("a"));
    QVERIFY(chip);
    chip->click();
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.first().at(0).toString(), QStringLiteral("tag-a"));

    QAbstractButton *footer = findButton(&card, QStringLiteral("查看全部标签"));
    QVERIFY(footer);
    footer->click();
    QCOMPARE(viewAll.count(), 1);

    card.setTags({{QStringLiteral("tag-a"), QStringLiteral("a")}});
    QCOMPARE(card.tags().size(), 1);
    QVERIFY(findButton(&card, QStringLiteral("查看全部标签")) == nullptr);
}


void TestHome::statsCardReplacesRows()
{
    SiteStatsCard card({});
    QVERIFY(card.items().isEmpty());
    const QList<SiteStatsItem> items = {
        {QStringLiteral("文章"), QStringLiteral("20"), SiteStatsItem::Icon::Article},
        {QStringLiteral("瞬间"), QStringLiteral("6"), SiteStatsItem::Icon::Forum},
        {QStringLiteral("分类"), QStringLiteral("2"), SiteStatsItem::Icon::Folder},
    };
    card.setItems(items);
    QCOMPARE(card.items().size(), 3);
    card.setItems({items.first()});
    QCOMPARE(card.items().size(), 1);
}

void TestHome::contentWidgetAppliesBreakpointLayout()
{
    ContentWidget widget(Home::HomeData{});
    auto *left = widget.findChild<QWidget *>(QStringLiteral("leftColumn"));
    auto *right = widget.findChild<QWidget *>(QStringLiteral("rightColumn"));
    auto *middle = widget.findChild<QWidget *>(QStringLiteral("middleColumn"));
    QVERIFY(left && right && middle);

    auto *parcelLayout = qobject_cast<QBoxLayout *>(left->parentWidget()->layout());
    QVERIFY(parcelLayout);

    // 桌面宽屏：左右栏都在，横向排列
    widget.applyLayout(ResponsiveLayout::forWidth(1600));
    QVERIFY(!left->isHidden());
    QVERIFY(!right->isHidden());
    QCOMPARE(parcelLayout->direction(), QBoxLayout::LeftToRight);

    // 平板：右栏收起，仍然是横向
    widget.applyLayout(ResponsiveLayout::forWidth(1100));
    QVERIFY(!left->isHidden());
    QVERIFY(right->isHidden());
    QCOMPARE(parcelLayout->direction(), QBoxLayout::LeftToRight);

    // 窄屏：单列堆叠，左栏排到中间栏之后
    widget.applyLayout(ResponsiveLayout::forWidth(900));
    QCOMPARE(parcelLayout->direction(), QBoxLayout::TopToBottom);
    QCOMPARE(parcelLayout->indexOf(left), 1);
    QVERIFY(left->minimumWidth() == 0);

    // 手机宽度：卡片切换为紧凑布局（卡片由数据驱动，这里手工挂一张验证 applyLayout 的批量下发）
    auto *postContainer = widget.findChild<QWidget *>(QStringLiteral("postContainer"));
    QVERIFY(postContainer);
    auto *card = new PostCard(PostCardData{}, postContainer);
    postContainer->layout()->addWidget(card);

    widget.applyLayout(ResponsiveLayout::forWidth(375));
    QVERIFY(card->isCompact());

    widget.applyLayout(ResponsiveLayout::forWidth(1440));
    QVERIFY(!card->isCompact());
}

void TestHome::cardButtonResizesForDynamicLabels()
{
    CardButton button(SvgIcon::Kind::Update, QString(), CardButton::Style::TonalText, 32, nullptr);
    QCOMPARE(button.minimumHeight(), 32);
    QCOMPARE(button.maximumHeight(), 32);
    const int iconOnlyWidth = button.width();
    const QImage iconOnly = button.grab().toImage();

    button.setLabel(QStringLiteral("GitHub"));
    QVERIFY(button.width() > iconOnlyWidth);
    QVERIFY(button.width() >= button.fontMetrics().horizontalAdvance(QStringLiteral("GitHub")) + 44);
    const QImage github = button.grab().toImage();
    QVERIFY2(regionDiffers(iconOnly, github, QRect(12, 4, button.width() - 40, button.height() - 8)),
             "GitHub 文案没有绘制出来");

    button.setLabel(QStringLiteral("查看全部系列的更长的按钮文案"));
    const int longWidth = button.width();
    QVERIFY(longWidth > github.width());
    const QImage longImage = button.grab().toImage();
    QVERIFY(regionDiffers(github, longImage,
                          QRect(12, 4, qMin(github.width(), longWidth) - 40, github.height() - 8)));

    button.setLabel(QStringLiteral("重试"));
    QCOMPARE(button.height(), 32);
    QVERIFY(button.width() < longWidth);
    QVERIFY(button.width() >= button.fontMetrics().horizontalAdvance(QStringLiteral("重试")) + 44);
    const QImage shortImage = button.grab().toImage();
    QVERIFY(regionDiffers(longImage, shortImage,
                          QRect(12, 4, qMin(shortImage.width(), longWidth) - 40, shortImage.height() - 8)));
}

void TestHome::announcementActionLabelGetsUsableWidth()
{
    AnnouncementCard card;
    AnnouncementData data;
    data.id = QStringLiteral("welcome");
    data.title = QStringLiteral("公告");
    data.text = QStringLiteral("正文");
    data.enabled = true;
    data.closable = true;
    data.actionLabel = QStringLiteral("GitHub");
    data.actionUrl = QStringLiteral("https://github.com");
    card.setAnnouncement(data);

    QAbstractButton *action = findButtonByAccessibleName(&card, QStringLiteral("GitHub"));
    QVERIFY(action);
    QVERIFY(!action->isHidden());
    QVERIFY(action->width() >= action->fontMetrics().horizontalAdvance(QStringLiteral("GitHub")) + 44);
    card.resize(280, card.sizeHint().height());
    card.show();
    QCoreApplication::processEvents();
    QCOMPARE(action->height(), 32);

    // 文案再次变化（长/短）时宽度同步，避免沿用旧尺寸裁剪。
    const int githubWidth = action->width();
    data.actionLabel = QStringLiteral("在 GitHub 上查看完整项目");
    card.setAnnouncement(data);
    action = findButtonByAccessibleName(&card, data.actionLabel);
    QVERIFY(action);
    QVERIFY(action->width() > githubWidth);
    data.actionLabel = QStringLiteral("重试");
    card.setAnnouncement(data);
    action = findButtonByAccessibleName(&card, data.actionLabel);
    QVERIFY(action);
    QVERIFY(action->width() >= action->fontMetrics().horizontalAdvance(data.actionLabel) + 44);
}

void TestHome::localFilteringPaginationAndCalendar()
{
    Home::HomeData data;
    data.today = QDate(2026, 12, 9);
    data.categories = {{"a", "A", 15}, {"b", "B", 1}};
    data.calendarDays = {{QDate(2026, 8, 2), 16}};
    for (int i = 0; i < 16; ++i) {
        Home::PostSummary post;
        post.id = QString::number(i);
        post.title = post.id;
        post.category.id = i < 15 ? "a" : "b";
        data.posts.append(post);
    }
    ContentWidget page(data);
    page.show();
    auto visibleCards = [&page] {
        QCoreApplication::processEvents();
        int count = 0;
        for (auto *child : page.findChildren<QWidget *>())
            if (dynamic_cast<PostCard *>(child) && !child->isHidden()) ++count;
        return count;
    };
    QCOMPARE(visibleCards(), 8);
    auto *pager = page.findChild<Pagination *>();
    QVERIFY(pager);
    QCOMPARE(pager->totalPages(), 2);
    auto *next = pager->findChild<QAbstractButton *>("nextPage");
    QVERIFY(next);
    next->click();
    QCOMPARE(visibleCards(), 8);
    QCOMPARE(pager->currentPage(), 2);
    QVERIFY(!next->isEnabled());
    QStringList ids;
    for (auto *child : page.findChildren<QWidget *>())
        if (auto *card = dynamic_cast<PostCard *>(child); card && !card->isHidden()) ids.append(card->data().id);
    QCOMPARE(ids, (QStringList{"8", "9", "10", "11", "12", "13", "14", "15"}));
    auto *bar = page.findChild<CategoryBar *>();
    QVERIFY(bar);
    auto *category = findButton(bar, "B");
    QVERIFY(category);
    category->click();
    QCOMPARE(visibleCards(), 1);
    QCOMPARE(bar->selectedCategoryId(), QStringLiteral("b"));
    QVERIFY(pager->isHidden());
    QCOMPARE(pager->currentPage(), 1);
    auto *calendar = page.findChild<CalendarCard *>();
    QVERIFY(calendar);
    calendar->setMonth(QDate(2026, 8, 1));
    auto *home = findButton(bar, QStringLiteral("首页"));
    QVERIFY(home);
    home->click();
    QCOMPARE(visibleCards(), 8);
    QVERIFY(!pager->isHidden());
    QCOMPARE(calendar->month(), QDate(2026, 8, 1)); // 筛选和分页不改变日历。
    bool marked = false;
    for (auto *day : calendar->findChildren<QAbstractButton *>())
        if (day->toolTip() == "2026-08-02") marked = day->property("hasPosts").toBool();
    QVERIFY(marked);
    category->click();
    QCOMPARE(visibleCards(), 1); // 重复切换不残留其他分类卡片。
}

void TestHome::paginationAdaptsToContainerAndJumpsToPage()
{
    Pagination pager;
    pager.setPage(1, 3);
    pager.resize(640, 48);
    pager.show();
    QCoreApplication::processEvents();
    auto *previous = pager.findChild<QAbstractButton *>("previousPage");
    auto *next = pager.findChild<QAbstractButton *>("nextPage");
    auto *jump = pager.findChild<QAbstractButton *>("jumpPage");
    auto *editor = pager.findChild<QLineEdit *>("pageInput");
    QVERIFY(previous && next && jump && editor);
    QSignalSpy requests(&pager, &Pagination::pageRequested);
    QVERIFY(!previous->isEnabled());
    auto *second = pager.findChild<QAbstractButton *>("page2");
    QVERIFY(second && second->isVisible());
    second->click();
    QCOMPARE(requests.takeFirst().first().toInt(), 2);
    pager.setPage(2, 3);
    pager.resize(639, 48);
    QCoreApplication::processEvents();
    QVERIFY(jump->isVisible());
    QCOMPARE(jump->text(), QStringLiteral("2/3"));
    jump->click();
    QVERIFY(editor->isVisible());
    QTest::keyClicks(editor, "3");
    QTest::keyClick(editor, Qt::Key_Return);
    QCOMPARE(requests.takeFirst().first().toInt(), 3);
    pager.setPage(3, 3);
    QVERIFY(!next->isEnabled());
    jump->click();
    QTest::keyClick(editor, Qt::Key_Escape);
    QVERIFY(editor->isHidden());
    QVERIFY(requests.isEmpty());
    jump->click();
    editor->setText("0");
    QTest::keyClick(editor, Qt::Key_Return);
    QVERIFY(editor->isHidden());
    QVERIFY(requests.isEmpty());
    jump->click();
    editor->setText("0");
    previous->setFocus();
    QCoreApplication::processEvents();
    QVERIFY(editor->isHidden());
    QVERIFY(requests.isEmpty());
    pager.setPage(10, 20);
    pager.resize(640, 48);
    QCoreApplication::processEvents();
    QStringList pages;
    for (auto *button : pager.findChildren<QAbstractButton *>())
        if (button->isVisible() && button->isCheckable()) pages.append(button->text());
    QCOMPARE(pages, (QStringList{"1", "8", "9", "10", "11", "12", "20"}));
    for (auto *button : pager.findChildren<QAbstractButton *>())
        if (button->isVisible()) QVERIFY(button->width() >= 48 && button->height() >= 48);
    pager.setPage(1, 1);
    QVERIFY(pager.isHidden());
    pager.setPage(1, 0);
    QVERIFY(pager.isHidden());
}

void TestHome::paginationKeepsNumbersAfterChangingPage()
{
    Pagination pager;
    pager.resize(800, 48);
    pager.setPage(1, 3);
    connect(&pager, &Pagination::pageRequested, &pager, [&pager](int page) { pager.setPage(page, 3); });
    pager.show();
    QCoreApplication::processEvents();
    auto numbersVisible = [&pager] {
        int visible = 0;
        for (auto *button : pager.findChildren<QAbstractButton *>())
            if (button->isCheckable() && !button->isHidden() && !button->visibleRegion().isEmpty()) ++visible;
        return visible == 3;
    };
    QVERIFY(numbersVisible());
    for (const auto &name : {"page2", "nextPage", "previousPage", "page2"})
    {
        auto *button = pager.findChild<QAbstractButton *>(name);
        QVERIFY(button);
        QTest::mouseClick(button, Qt::LeftButton);
        QCoreApplication::processEvents();
        QVERIFY2(numbersVisible(), name); // 不借助窗口缩放恢复页码显示。
    }
}

void TestHome::wavesMatchShironeBreakpoints()
{
    QCOMPARE(layoutForViewport({479, 500}).waveHeight, 40);
    QCOMPARE(layoutForViewport({480, 500}).waveHeight, 48);
    QCOMPARE(layoutForViewport({767, 500}).waveHeight, 48);
    QCOMPARE(layoutForViewport({768, 500}).waveHeight, 75);
    QCOMPARE(layoutForViewport({1600, 2000}).waveHeight, 152);
    QDir().mkpath("build/waves");
    const QList<int> widths = {375, 479, 480, 767, 768, 1023, 1024, 1279, 1280, 1600};
    for (auto theme : {Theme::Light, Theme::Dark}) {
        ThemeModeController::controller().setAppTheme(theme);
        for (int width : widths) {
            QWidget host;
            const auto metrics = layoutForViewport({width, 900});
            host.resize(width, metrics.waveHeight);
            WaveWidget wave(&host);
            wave.resize(host.size());
            wave.setCompact(metrics.compactPostCards);
            wave.setAnimationEnabled(true);
            host.show();
            QTest::qWait(120);
            QImage image(host.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            wave.render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
            // Transparent above the edge, filled near the bottom, including both cache edges.
            QCOMPARE(image.pixelColor(width / 2, 0).alpha(), 0);
            QVERIFY(image.pixelColor(0, image.height() - 1).alpha() > 0);
            QVERIFY(image.pixelColor(width - 1, image.height() - 1).alpha() > 0);
            QVERIFY(image.save(QString("build/waves/%1-%2.png")
                .arg(theme == Theme::Light ? "light" : "dark").arg(width)));
        }
    }
}

void TestHome::svgWaveAnimationCompatibility()
{
    for (const auto path : {ResourcePath::Local::BannerWaveCss,
                            ResourcePath::Local::BannerWave, ResourcePath::Local::BannerWaveCompact}) {
        QSvgRenderer renderer(QString::fromUtf8(path));
        QVERIFY(renderer.isValid());
        QSignalSpy repaint(&renderer, &QSvgRenderer::repaintNeeded);
        auto frame = [&renderer] {
            QImage result(960, 168, QImage::Format_ARGB32_Premultiplied);
            result.fill(Qt::transparent);
            QPainter painter(&result);
            renderer.render(&painter, QRectF(0, 0, 960, 168));
            return result;
        };
        const auto before = frame();
        QTest::qWait(700);
        const auto after = frame();
        const bool moved = regionDiffers(before, after, before.rect());
        qInfo() << "SVG compatibility:" << path << "animated=" << renderer.animated()
                << "repaints=" << repaint.count() << "pixelsChanged=" << moved;
        QVERIFY(before.save(QString("build/waves/svg-%1-before.png").arg(QFileInfo(path).baseName())));
        QVERIFY(after.save(QString("build/waves/svg-%1-after.png").arg(QFileInfo(path).baseName())));
        if (QString::fromUtf8(path) != QString::fromUtf8(ResourcePath::Local::BannerWaveCss)) {
            QVERIFY(renderer.animated());
            QVERIFY(repaint.count() > 0);
            QVERIFY(moved);
            renderer.setAnimationEnabled(false);
            // Qt stops automatic repaint requests; explicit render() still evaluates elapsed time.
            repaint.clear();
            QTest::qWait(150);
            QCOMPARE(repaint.count(), 0);
        }
    }
}

QTEST_MAIN(TestHome)
#include "tst_home.moc"
