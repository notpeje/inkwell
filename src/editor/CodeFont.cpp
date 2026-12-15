#include "editor/CodeFont.h"

#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetrics>

#include <algorithm>

namespace {

const QString Preferred = QStringLiteral("JetBrains Mono");
const QString PreferredPlain = QStringLiteral("JetBrains Mono NL");
constexpr double LineHeight = 1.43;   // hauteur de ligne / taille de la police

} // namespace

QFont CodeFont::font(const QString &family, int size)
{
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (!family.isEmpty())
        font = QFont(family);
    else if (QFontDatabase::hasFamily(Preferred))
        font.setFamily(Preferred);
    font.setStyleHint(QFont::Monospace);
    if (size > 0)
        font.setPointSize(size);
    return font;
}

QFont CodeFont::withoutLigatures(const QFont &font)
{
    QFont plain = font;
    if (font.family() == Preferred && QFontDatabase::hasFamily(PreferredPlain))
        plain.setFamily(PreferredPlain);
    return plain;
}

int CodeFont::extraLineSpacing(const QFont &font)
{
    const int wanted = qRound(QFontInfo(font).pixelSize() * LineHeight);
    return std::max(0, wanted - QFontMetrics(font).height());
}
