//
// Created by TX on 2026/6/23.
//

#ifndef MIZUKI_QT_PROFILECARD_H
#define MIZUKI_QT_PROFILECARD_H

#include <QWidget>


class AvatarButton;
class QVBoxLayout;
class QLabel;

// 只展示页面传入的资料与头像；头像图片由页面层请求后注入。
class ProfileCard : public QWidget
{
    Q_OBJECT

public:
    explicit ProfileCard(QWidget *parent);
    void setProfile(const QString &name, const QString &bio);
    void setAvatar(const QPixmap &avatar);
    void setCompact(bool compact);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void updateAvatarSize();
    void applyBio();
    bool _compact = false;
    QString _bioText;
    QVBoxLayout *_cardLayout;
    AvatarButton *_avatar;
    QLabel *_name;
    QLabel *_bio;
    QWidget *_accent;

private slots:
    void updateColors();
};


#endif //MIZUKI_QT_PROFILECARD_H
