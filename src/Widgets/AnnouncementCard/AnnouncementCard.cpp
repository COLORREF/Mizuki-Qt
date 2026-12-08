#include "AnnouncementCard.h"
#include "Widgets/CardControls/CardButton.h"
#include "Core/UiFont.h"
#include "Core/Paltette/Palette.h"
#include <QLabel>
#include <QVBoxLayout>

AnnouncementCard::AnnouncementCard(const QString &message, QWidget *parent)
    : SidebarCard(QStringLiteral("公告"), parent)
{
    auto *text = new QLabel(this);
    text->setFont(UiFont::make(14));
    text->setWordWrap(true);
    text->setMinimumWidth(0);
    text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    // 与参考公告保持1.6倍行高，转义文本避免当作HTML内容执行。
    QString html = message.toHtmlEscaped().replace("\n", "<br>");
    text->setText("<p style='line-height:160%; margin:0'>" + html + "</p>");
    text->setTextFormat(Qt::RichText);
    const auto recolor = [text] {
        QPalette palette = text->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        text->setPalette(palette);
    };
    connect(&Palette::instance(), &Palette::appColorChange, text, recolor);
    recolor();
    contentLayout->addWidget(text);
    contentLayout->setSpacing(12);
    auto *actions = new QHBoxLayout;
    actions->setSpacing(12);
    actions->addWidget(new CardButton(SvgIcon::Kind::Outward, "GitHub", CardButton::Style::TonalText, 32, this));
    actions->addStretch();
    actions->addWidget(new CardButton(SvgIcon::Kind::Close, QStringLiteral("关闭公告"), CardButton::Style::Close, 32, this));
    contentLayout->addLayout(actions);
}
