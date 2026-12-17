#include "draw/HandFont.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QTransform>

#include <algorithm>
#include <cmath>

// Les ressources d'une bibliothèque statique ne s'enregistrent pas seules ; hors de tout
// espace de noms, exigé par Q_INIT_RESOURCE.
static void initResources()
{
    Q_INIT_RESOURCE(draw);
}

namespace {

constexpr int ReferenceSize = 100;   // mesures à grande taille, puis mise à l'échelle

const QString &family()
{
    static const QString name = [] {
        initResources();
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Virgil.woff2"));
        const QStringList families = QFontDatabase::applicationFontFamilies(id);
        return families.isEmpty() ? QStringLiteral("sans-serif") : families.first();
    }();
    return name;
}

const QFont &referenceFont()
{
    static const QFont font = [] {
        QFont f(family());
        f.setPixelSize(ReferenceSize);
        f.setHintingPreference(QFont::PreferNoHinting);
        return f;
    }();
    return font;
}

} // namespace

namespace HandFont {

QFont font(double pixelSize)
{
    QFont f = referenceFont();
    f.setPixelSize(std::max(1, static_cast<int>(std::lround(pixelSize))));
    return f;
}

QSizeF textSize(const QString &text, double pixelSize)
{
    const QFontMetricsF metrics(referenceFont());
    const QStringList lines = text.split(u'\n');
    double width = 0;
    for (const QString &line : lines)
        width = std::max(width, metrics.horizontalAdvance(line));
    return {width * pixelSize / ReferenceSize, lines.size() * pixelSize * LineHeight};
}

QPainterPath textPath(const QString &text, double pixelSize, double width, Qt::Alignment align)
{
    const QFontMetricsF metrics(referenceFont());
    const double scale = pixelSize / ReferenceSize;
    const double lineHeight = ReferenceSize * LineHeight;
    double y = (lineHeight - metrics.ascent() - metrics.descent()) / 2 + metrics.ascent();
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    for (const QString &line : text.split(u'\n')) {
        const double free = width / scale - metrics.horizontalAdvance(line);
        const double x = align & Qt::AlignHCenter ? free / 2 : align & Qt::AlignRight ? free : 0;
        path.addText(x, y, referenceFont(), line);
        y += lineHeight;
    }
    return QTransform::fromScale(scale, scale).map(path);
}

} // namespace HandFont
