#pragma once
#include <QColor>
#include <QRectF>
class QPainter;

// 自绘线性图标唯一入口，坐标以20×20为基准。
class DrawnIcon
{
public:
    enum class Kind { Article, Forum, Folder, Tag, Book, Edit, Calendar, Update, Chevron, Pin, Lock };
    static void paint(QPainter &painter, Kind icon, const QRectF &rect, QColor color);
};
