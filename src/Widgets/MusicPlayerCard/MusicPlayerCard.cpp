#include "MusicPlayerCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "ImageProcessing/ImageScaler.h"
#include "Core/UiFont.h"
#include "Core/Paltette/Palette.h"
#include <QLabel>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <QVBoxLayout>

namespace {
QString timeText(int seconds)
{
    return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
}

class TrackLabel : public QWidget
{
public:
    TrackLabel(const QString &text, int pixels, QFont::Weight weight, ColorRole role, QWidget *parent)
        : QWidget(parent), _text(text), _role(role)
    {
        setFont(UiFont::make(pixels, weight));
        setFixedHeight(pixels == 14 ? 20 : 18);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setAccessibleName(text);
        setToolTip(text);
        connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::TextAntialiasing);
        painter.setFont(font());
        painter.setPen(Palette::instance()[_role]);
        painter.drawText(rect(), Qt::AlignVCenter, fontMetrics().elidedText(_text, Qt::ElideRight, width()));
    }
private:
    QString _text;
    ColorRole _role;
};

class MusicSlider : public QSlider
{
public:
    MusicSlider(bool volume, QWidget *parent) : QSlider(Qt::Horizontal, parent), _volume(volume)
    {
        setFixedHeight(20);
        setMinimumWidth(0);
        if (volume) setFixedWidth(52);
        setCursor(Qt::PointingHandCursor);
        connect(&Palette::instance(), &Palette::appColorChange, this, &MusicSlider::updateColors);
        updateColors();
    }
private:
    void updateColors()
    {
        auto &colors = Palette::instance();
        const int handle = _volume ? 8 : 12;
        setStyleSheet(QString(
            "QSlider::groove:horizontal {height:4px; border-radius:2px; background:%1;}"
            "QSlider::sub-page:horizontal {background:%2; border-radius:2px;}"
            "QSlider::handle:horizontal {width:%3px; height:%3px; margin:-%4px 0; border-radius:%5px; background:%2; border:1px solid %6;}"
            "QSlider::handle:horizontal:hover {border:1px solid %2;}"
            "QSlider:focus {border:1px solid %2; border-radius:8px;}"
        ).arg(colors[ColorRole::SurfaceContainerHighest].name(), colors[ColorRole::Primary].name())
         .arg(handle).arg((handle - 4) / 2).arg(handle / 2).arg(colors[ColorRole::SurfaceContainerLowest].name()));
    }
    bool _volume;
};
}

MusicPlayerCard::MusicPlayerCard(const MusicTrack &track, QWidget *parent)
    : SidebarCard(QStringLiteral("音乐播放器"), parent), _cover(new QLabel(this))
{
    contentLayout->setSpacing(12);
    auto *trackRow = new QHBoxLayout;
    trackRow->setSpacing(12);
    _cover->setFixedSize(52, 52);
    _cover->setAccessibleName(QStringLiteral("音乐封面"));
    trackRow->addWidget(_cover, 0, Qt::AlignVCenter);
    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    details->addWidget(new TrackLabel(track.title, 14, QFont::Medium, ColorRole::OnSurface, this));
    details->addWidget(new TrackLabel(track.artist, 12, QFont::Normal, ColorRole::OnSurfaceVariant, this));
    auto *submeta = new QHBoxLayout;
    submeta->setSpacing(4);
    auto *time = new QLabel("0:00 / " + timeText(track.durationSeconds), this);
    time->setFont(UiFont::make(12));
    submeta->addWidget(time);
    submeta->addStretch();
    auto *mute = new CardButton(SvgIcon::Kind::Volume, QStringLiteral("静音"), CardButton::Style::Plain, 20, this);
    auto *volume = new MusicSlider(true, this);
    volume->setRange(0, 100);
    volume->setValue(70);
    volume->setAccessibleName(QStringLiteral("音量"));
    submeta->addWidget(mute);
    submeta->addWidget(volume);
    details->addLayout(submeta);
    trackRow->addLayout(details, 1);
    contentLayout->addLayout(trackRow);
    auto *progress = new MusicSlider(false, this);
    progress->setRange(0, track.durationSeconds);
    progress->setAccessibleName(QStringLiteral("播放进度"));
    contentLayout->addWidget(progress);
    auto *controls = new QHBoxLayout;
    controls->setContentsMargins(4, 0, 4, 0);
    controls->setSpacing(0);
    auto *mode = new CardButton(SvgIcon::Kind::Repeat, QStringLiteral("播放模式"), CardButton::Style::Plain, 32, this);
    auto *previous = new CardButton(SvgIcon::Kind::Previous, QStringLiteral("上一首"), CardButton::Style::Plain, 40, this);
    auto *play = new CardButton(SvgIcon::Kind::Play, QStringLiteral("播放"), CardButton::Style::Filled, 56, this);
    auto *next = new CardButton(SvgIcon::Kind::Next, QStringLiteral("下一首"), CardButton::Style::Plain, 40, this);
    auto *playlist = new CardButton(SvgIcon::Kind::Playlist, QStringLiteral("播放列表"), CardButton::Style::Plain, 32, this);
    const QList<CardButton *> buttons = {mode, previous, play, next, playlist};
    for (int index = 0; index < buttons.size(); ++index) {
        if (index) controls->addStretch();
        controls->addWidget(buttons[index]);
    }
    contentLayout->addLayout(controls);
    play->setCheckable(true);
    mode->setCheckable(true);
    // TODO: 仅预览播放/暂停、音量和进度状态，正式媒体播放由后续模块接入。
    connect(play, &QAbstractButton::toggled, this, [play](bool checked) {
        play->setIconKind(checked ? SvgIcon::Kind::Pause : SvgIcon::Kind::Play);
        play->setAccessibleName(checked ? QStringLiteral("暂停") : QStringLiteral("播放"));
        play->setToolTip(play->accessibleName());
    });
    connect(progress, &QSlider::valueChanged, this, [time, track](int value) {
        time->setText(timeText(value) + " / " + timeText(track.durationSeconds));
    });
    connect(mute, &QAbstractButton::clicked, this, [volume] { volume->setValue(volume->value() ? 0 : 70); });
    connect(volume, &QSlider::valueChanged, this, [mute](int value) {
        mute->setIconKind(value ? SvgIcon::Kind::Volume : SvgIcon::Kind::Muted);
        mute->setAccessibleName(value ? QStringLiteral("静音") : QStringLiteral("取消静音"));
        mute->setToolTip(mute->accessibleName());
    });
    const auto recolor = [this, time] {
        QPalette palette = time->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        time->setPalette(palette);
        rebuildCover();
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, recolor);
    recolor();
}

void MusicPlayerCard::setCover(const QPixmap &cover)
{
    _coverSource = cover;
    rebuildCover();
}

void MusicPlayerCard::rebuildCover()
{
    const qreal dpr = devicePixelRatioF();
    QPixmap result(QSize(qRound(52 * dpr), qRound(52 * dpr)));
    result.setDevicePixelRatio(dpr);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addEllipse(QRectF(2, 2, 48, 48));
    painter.setClipPath(clip);
    painter.fillRect(QRectF(0, 0, 52, 52), Palette::instance()[ColorRole::SecondaryContainer]);
    if (!_coverSource.isNull()) {
        const QImage image = ImageScaler::scale(_coverSource.toImage(), QSize(48, 48), dpr);
        painter.drawImage(QRectF(2, 2, 48, 48), image);
    }
    painter.setClipping(false);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Palette::instance()[ColorRole::OutlineVariant], 1));
    painter.drawEllipse(QRectF(0.5, 0.5, 51, 51));
    painter.end();
    _cover->setPixmap(result);
}

bool MusicPlayerCard::event(QEvent *event)
{
    const bool handled = SidebarCard::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange) rebuildCover();
    return handled;
}
