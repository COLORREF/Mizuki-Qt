#pragma once
#include <QFont>
#include <QStringList>

namespace UiFont {
// 灰度抗锯齿避免小字号的彩色边缘，无 hinting 保留矢量轮廓。
inline QFont make(int pixels, QFont::Weight weight = QFont::Normal)
{
    QFont font;
    font.setFamilies({QStringLiteral("Outfit"), QStringLiteral("Yozai Medium")});
    font.setPixelSize(pixels);
    font.setWeight(weight);
    font.setStyleStrategy(QFont::StyleStrategy(QFont::PreferAntialias | QFont::NoSubpixelAntialias));
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}
}
