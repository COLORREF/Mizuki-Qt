#ifndef MIZUKI_QT_APPRESOURCETYPES_H
#define MIZUKI_QT_APPRESOURCETYPES_H
#include <QList>
#include <QUrl>

struct BannerSources
{
    QList<QUrl> desktopLight;
    QList<QUrl> desktopDark;
    QList<QUrl> mobileLight;
    QList<QUrl> mobileDark;
};

#endif // MIZUKI_QT_APPRESOURCETYPES_H
