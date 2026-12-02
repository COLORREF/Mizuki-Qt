#include "widget.h"
#include "Core/SizeManager/SizeManager.h"
#include <QResizeEvent>

Widget::Widget(QWidget *parent) : BasicFramework(parent) {}
Widget::~Widget() = default;

void Widget::resizeEvent(QResizeEvent *event)
{
    BasicFramework::resizeEvent(event);
    // The window owns the viewport; the manager never queries global widgets.
    SizeManager::manager()->setViewportSize(event->size());
}
