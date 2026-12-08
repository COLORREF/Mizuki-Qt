#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"
#include <QPixmap>
class QLabel;

struct MusicTrack
{
    QString title;
    QString artist;
    int durationSeconds = 0;
};

// UI 原型：滑块与播放按钮仅改变本地显示状态，不加载音频。
class MusicPlayerCard : public SidebarCard
{
public:
    explicit MusicPlayerCard(const MusicTrack &track, QWidget *parent = nullptr);
    void setCover(const QPixmap &cover);
private:
    QLabel *_cover;
    QPixmap _coverSource;
    void rebuildCover();
    bool event(QEvent *event) override;
};
