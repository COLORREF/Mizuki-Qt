#pragma once
#include "Widgets/MizukiCard/MizukiCard.h"
#include "ImageProcessing/ImageRenderCache.h"
#include <QStringList>

struct PostCardData
{
    QString title;
    QString date;
    QString category;
    QString wordCount;
    QString description;
    QStringList tags;
    bool pinned = false;
    bool encrypted = false;
    bool hasCover = false;
};

class PostCard : public MizukiCard
{
    Q_OBJECT
public:
    explicit PostCard(const PostCardData &data, QWidget *parent = nullptr);
    void setCover(const QPixmap &cover);
    void setCompact(bool compact);
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool event(QEvent *event) override;
private:
    struct Layout;
    Layout calculateLayout(int width) const;
    void updateLayout();
    bool _compact = false; // 页面传入视口 md 断点，不根据卡片自身宽度推断。
    PostCardData _data;
    ImageRenderCache _cover;
};
