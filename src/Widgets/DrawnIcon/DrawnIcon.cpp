#include "DrawnIcon.h"
#include <QPainter>
#include <QPainterPath>

// 20px 线性图标，绘制在参考项目 32px tonal 徽标内。
void DrawnIcon::paint(QPainter &painter, Kind icon, const QRectF &rect, QColor color)
{
    using Icon = Kind;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(rect.topLeft());
    painter.scale(rect.width() / 20, rect.height() / 20);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (icon) {
    case Icon::Article:
        painter.drawRoundedRect(QRectF(3, 2, 14, 16), 2, 2);
        painter.drawLine(6, 6, 14, 6); painter.drawLine(6, 10, 14, 10); painter.drawLine(6, 14, 11, 14);
        break;
    case Icon::Forum: {
        QPainterPath bubble; bubble.moveTo(3, 3); bubble.lineTo(16, 3); bubble.lineTo(16, 13);
        bubble.lineTo(7, 13); bubble.lineTo(3, 17); bubble.closeSubpath(); painter.drawPath(bubble);
        painter.drawLine(6, 7, 13, 7); painter.drawLine(6, 10, 11, 10); break;
    }
    case Icon::Folder: {
        QPainterPath folder; folder.moveTo(2, 5); folder.lineTo(8, 5); folder.lineTo(10, 7);
        folder.lineTo(18, 7); folder.lineTo(18, 17); folder.lineTo(2, 17); folder.closeSubpath();
        painter.drawPath(folder); break;
    }
    case Icon::Tag:
        painter.drawLine(7, 2, 5, 18); painter.drawLine(14, 2, 12, 18);
        painter.drawLine(2, 7, 18, 7); painter.drawLine(2, 13, 18, 13); break;
    case Icon::Book:
        painter.drawRoundedRect(QRectF(2, 3, 16, 14), 2, 2); painter.drawLine(10, 3, 10, 17); break;
    case Icon::Edit:
        painter.drawLine(3, 15, 3, 18); painter.drawLine(3, 18, 6, 18);
        painter.drawLine(3, 15, 14, 4); painter.drawLine(6, 18, 17, 7);
        painter.drawLine(14, 4, 17, 7); painter.drawLine(11, 17, 18, 17); break;
    case Icon::Calendar:
        painter.drawRoundedRect(QRectF(2, 4, 16, 14), 2, 2); painter.drawLine(2, 8, 18, 8);
        painter.drawLine(6, 2, 6, 5); painter.drawLine(14, 2, 14, 5);
        painter.drawPoint(6, 12); painter.drawPoint(10, 12); painter.drawPoint(14, 12); break;
    case Icon::Update:
        painter.drawArc(QRectF(3, 3, 14, 14), 40 * 16, 290 * 16);
        painter.drawLine(17, 3, 17, 8); painter.drawLine(17, 8, 12, 8);
        painter.drawLine(10, 6, 10, 10); painter.drawLine(10, 10, 13, 12); break;
    case Icon::Chevron:
        painter.drawLine(7, 4, 13, 10); painter.drawLine(13, 10, 7, 16); break;
    case Icon::Pin:
        painter.drawLine(7, 3, 13, 3); painter.drawLine(8, 3, 8, 9);
        painter.drawLine(12, 3, 12, 9); painter.drawLine(6, 11, 14, 11);
        painter.drawLine(8, 9, 6, 11); painter.drawLine(12, 9, 14, 11);
        painter.drawLine(10, 11, 10, 18); break;
    case Icon::Lock:
        painter.drawRoundedRect(QRectF(4, 9, 12, 9), 2, 2);
        painter.drawArc(QRectF(6, 2, 8, 12), 0, 180 * 16);
        painter.drawLine(10, 12, 10, 15); break;
    }
    painter.restore();
}
