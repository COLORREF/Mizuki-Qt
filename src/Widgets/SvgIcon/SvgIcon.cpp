#include "SvgIcon.h"
#include <QFile>
#include <QDebug>
#include <QPainter>
#include <QPixmapCache>
#include <QSvgRenderer>
#include <QtMath>
#include <iterator>

namespace {
constexpr const char *IconNames[] = {
    "article-outline-rounded",
    "forum-outline-rounded",
    "folder-outline-rounded",
    "tag-rounded",
    "book-2-outline-rounded",
    "auto-stories-outline-rounded",
    "edit-note-outline-rounded",
    "calendar-today-outline-rounded",
    "calendar-month-outline-rounded",
    "update-rounded",
    "chevron-right-rounded",
    "chevron-left-rounded",
    "keep-rounded",
    "lock-rounded",
    "play-arrow-rounded",
    "pause-rounded",
    "skip-previous-rounded",
    "skip-next-rounded",
    "repeat-rounded",
    "queue-music-rounded",
    "volume-up-rounded",
    "volume-off-rounded",
    "close-rounded",
    "arrow-outward-rounded",
    "home",
};
static_assert(std::size(IconNames) == static_cast<int>(SvgIcon::Kind::Count));
}

QString SvgIcon::resourcePath(Kind icon)
{
    return QStringLiteral(":/icons/MaterialSymbols/%1.svg").arg(QLatin1String(IconNames[static_cast<int>(icon)]));
}

void SvgIcon::paint(QPainter &painter, Kind icon, const QRectF &rect, QColor color)
{
    if (rect.isEmpty()) return;
    const qreal dpr = painter.device()->devicePixelRatioF();
    const QSize pixels(qCeil(rect.width() * dpr), qCeil(rect.height() * dpr));
    const QString path = resourcePath(icon);
    const QString rgb = color.name(QColor::HexRgb);
    const QString key = QStringLiteral("mizuki-svg:%1:%2x%3:%4:%5")
        .arg(path).arg(pixels.width()).arg(pixels.height()).arg(dpr).arg(rgb);
    QPixmap pixmap;
    if (!QPixmapCache::find(key, &pixmap)) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            qWarning() << "无法读取 SVG 图标:" << path;
            return;
        }
        QByteArray svg = file.readAll();
        svg.replace("currentColor", rgb.toUtf8());
        QSvgRenderer renderer(svg);
        if (!renderer.isValid()) {
            qWarning() << "无效的 SVG 图标:" << path;
            return;
        }
        pixmap = QPixmap(pixels);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter iconPainter(&pixmap);
        renderer.render(&iconPainter, QRectF(QPointF(), QSizeF(pixels) / dpr));
        iconPainter.end();
        QPixmapCache::insert(key, pixmap);
    }
    painter.save();
    painter.setOpacity(painter.opacity() * color.alphaF());
    painter.drawPixmap(rect, pixmap, QRectF(pixmap.rect()));
    painter.restore();
}
