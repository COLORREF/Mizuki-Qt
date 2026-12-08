#pragma once
#include "Widgets/SidebarCards/SidebarCards.h"

class AnnouncementCard : public SidebarCard
{
public:
    explicit AnnouncementCard(const QString &message, QWidget *parent = nullptr);
};
