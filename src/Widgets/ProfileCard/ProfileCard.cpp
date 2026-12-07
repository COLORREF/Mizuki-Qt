#include "Core/UiFont.h"
#include "Core/SizeManager/UiMetrics.h"
//
// Created by TX on 2026/6/23.
//

#include "ProfileCard.h"
#include "AvatarButton.h"

#include <QPainter>
#include <QPainterPath>
#include <QLabel>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVBoxLayout>
#include <QResizeEvent>

#include "Core/Paltette/Palette.h"
#include "Core/ResourceManager/ResourceManager.h"
#include "Core/Theme/ThemeModeController.h"

constexpr int kCornerRadius = UiMetrics::CardRadius;

ProfileCard::ProfileCard(QWidget *parent) :
    QWidget(parent),
    _cardLayout(new QVBoxLayout(this)),
    _avatar(new AvatarButton(this)),
    _name(new QLabel(this)),
    _bio(new QLabel(this)),
    _accent(new QWidget(this))
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAutoFillBackground(false);

    constexpr int padding = UiMetrics::CardPadding;
    _cardLayout->setContentsMargins(padding, padding, padding, padding);
    _cardLayout->setSpacing(0);
    _cardLayout->addWidget(_avatar, 0, Qt::AlignHCenter);
    QFile profile(":/Profiles/Profile.json");
    if (profile.open(QIODevice::ReadOnly))
    {
        const auto config = QJsonDocument::fromJson(profile.readAll()).object();
        _name->setText(config.value("name").toString());
        _bio->setText(config.value("bio").toString());
    }
    _name->setAlignment(Qt::AlignCenter);
    _bio->setAlignment(Qt::AlignCenter);
    _bio->setWordWrap(true);
    // Shirone title-large (22/28), body-medium (14/21). Component-local typography.
    QFont bioFont = UiFont::make(14);
    bioFont.setFamilies({QStringLiteral("Outfit"), QStringLiteral("Yozai Medium")});
    bioFont.setPixelSize(14);
    _bio->setFont(bioFont);
    QFont nameFont = UiFont::make(22, QFont::Bold);
    nameFont.setFamilies({QStringLiteral("Outfit"), QStringLiteral("Yozai Medium")});
    nameFont.setBold(true);
    nameFont.setPixelSize(22);
    _name->setFont(nameFont);
    _name->setFixedHeight(28);
    // The info area has an additional 8px horizontal inset in Profile.astro.
    _name->setContentsMargins(8, 0, 8, 0);
    _bio->setContentsMargins(8, 0, 8, 0);
    _accent->setFixedSize(20, 4);
    _cardLayout->addSpacing(12);
    _cardLayout->addWidget(_name);
    _cardLayout->addSpacing(4);
    _cardLayout->addWidget(_accent, 0, Qt::AlignHCenter);
    _cardLayout->addSpacing(8);
    // Rich text supplies the CSS line-height without embedding colors in the text.
    _bio->setTextFormat(Qt::RichText);
    _bio->setText(QStringLiteral("<p style='line-height:150%; margin:0'>%1</p>")
                  .arg(_bio->text().toHtmlEscaped()));
    _cardLayout->addWidget(_bio);
    _cardLayout->addSpacing(12);

    // 异步加载后端头像
    connect(&ResourceManager::manager(), &ResourceManager::avatarReady, _avatar, &AvatarButton::setAvatarPixmap);
    ResourceManager::manager().loadAvatar();

    // 色相 / 主题切换 → 重绘
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ProfileCard::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this, QOverload<>::of(&ProfileCard::update));
    connect(&Palette::instance(), &Palette::appColorChange, this, &ProfileCard::updateColors);
    updateColors();
}

// ── 绘制圆角卡片背景 + 边框（颜色直接从 Palette 获取） ──
void ProfileCard::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::RenderHint::Antialiasing);

    const QRectF r = rect().toRectF().adjusted(0, 0, -0.5, -0.5);

    // 背景
    QPainterPath bgPath;
    bgPath.addRoundedRect(r, kCornerRadius, kCornerRadius);
    painter.fillPath(bgPath, Palette::instance()[ColorRole::CardBg]);


}

void ProfileCard::updateColors()
{

    QPalette namePalette = _name->palette();
    namePalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurface]);
    _name->setPalette(namePalette);
    QPalette bioPalette = _bio->palette();
    bioPalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
    _bio->setPalette(bioPalette);
    _accent->setStyleSheet(QStringLiteral("background-color:%1; border-radius:2px;")
        .arg(Palette::instance()[ColorRole::Primary].name()));

    update();
}

void ProfileCard::setCompact(bool compact)
{
    if (_compact == compact) return;
    _compact = compact;
    _cardLayout->setContentsMargins(UiMetrics::CardPadding, compact ? 16 : UiMetrics::CardPadding,
                                    UiMetrics::CardPadding, UiMetrics::CardPadding);
    updateAvatarSize();
}

void ProfileCard::updateAvatarSize()
{
    const int available = qMax(1, width() - 2 * UiMetrics::CardPadding);
    _avatar->setFixedWidth(_compact ? qMin(176, available) : available);
    updateGeometry();
}

void ProfileCard::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateAvatarSize();
}
