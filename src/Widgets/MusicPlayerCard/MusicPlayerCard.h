#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QPixmap>
class QLabel;
class CardButton;
class TrackLabel;
class MusicSlider;

struct MusicTrack
{
    QString title;
    QString artist;
    int durationSeconds = -1; // -1 表示时长未知
};

// 只展示曲目元数据与本地交互状态，不加载音频。
class MusicPlayerCard : public SidebarCard
{
public:
    explicit MusicPlayerCard(QWidget *parent = nullptr);

    // 整体替换当前曲目；空标题表示播放列表为空，控件进入不可用状态。
    void setTrack(const MusicTrack &track);
    const MusicTrack &track() const { return _track; }
    void setCover(const QPixmap &cover);
    void clearCover();
    void setVolumePercent(int percent);

private:
    void updateTimeLabel(int position);
    void updateEnabledState();
    void rebuildCover();
    bool event(QEvent *event) override;

    TrackLabel *_titleLabel;
    TrackLabel *_artistLabel;
    QLabel *_timeLabel;
    MusicSlider *_progress;
    MusicSlider *_volume;
    CardButton *_playButton;
    CardButton *_muteButton;
    QList<CardButton *> _controls;
    MusicTrack _track;
    QPixmap _coverSource;
    QLabel *_cover;
};
