#pragma once
#include <QList>
#include <QUrl>

struct BannerSources
{
    QList<QUrl> desktopLight;
    QList<QUrl> desktopDark;
    QList<QUrl> mobileLight;
    QList<QUrl> mobileDark;
};
