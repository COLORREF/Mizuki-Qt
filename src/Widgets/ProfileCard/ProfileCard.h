//
// Created by TX on 2026/6/23.
//

#ifndef MIZUKI_QT_PROFILECARD_H
#define MIZUKI_QT_PROFILECARD_H

#include <QWidget>


class AvatarButton;
class QVBoxLayout;
class QLabel;

class ProfileCard : public QWidget
{
    Q_OBJECT

public:
    explicit ProfileCard(QWidget *parent);
    void setCompact(bool compact);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void updateAvatarSize();
    bool _compact = false;
    QVBoxLayout *_cardLayout;
    AvatarButton *_avatar;
    QLabel *_name;
    QLabel *_bio;
    QWidget *_accent;

private slots:
    void updateColors();
};


#endif //MIZUKI_QT_PROFILECARD_H
