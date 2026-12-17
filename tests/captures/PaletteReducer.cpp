#include "PaletteReducer.h"

#include <QHash>

#include <algorithm>
#include <limits>
#include <utility>

namespace {

constexpr int kMaxColors = 256;

int distance(QRgb a, QRgb b)
{
    const int r = qRed(a) - qRed(b);
    const int g = qGreen(a) - qGreen(b);
    const int u = qBlue(a) - qBlue(b);
    return r * r + g * g + u * u;
}

// Couleurs les plus fréquentes, éloignées d'au moins `gap` les unes des autres.
QList<QRgb> pick(const QList<std::pair<int, QRgb>> &byCount, int gap)
{
    QList<QRgb> palette;
    for (const auto &[count, color] : byCount) {
        const bool tooClose = std::any_of(palette.cbegin(), palette.cend(),
                                          [color = color, gap](QRgb p) { return distance(p, color) < gap; });
        if (!tooClose)
            palette.append(color);
        if (palette.size() == kMaxColors)
            break;
    }
    return palette;
}

} // namespace

QImage PaletteReducer::reduce(const QImage &image)
{
    const QImage source = image.convertToFormat(QImage::Format_RGB32);
    QHash<QRgb, int> counts;
    for (int y = 0; y < source.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        for (int x = 0; x < source.width(); ++x)
            ++counts[line[x]];
    }
    QList<std::pair<int, QRgb>> byCount;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        byCount.append({it.value(), it.key()});
    std::sort(byCount.begin(), byCount.end(), std::greater<>());   // à égalité : par couleur

    // Écart resserré jusqu'à remplir la palette.
    QList<QRgb> palette;
    for (int gap = 1200; gap > 2 && palette.size() < kMaxColors; gap = gap * 3 / 4)
        palette = pick(byCount, gap);

    QHash<QRgb, uchar> nearest;
    for (const auto &[count, color] : std::as_const(byCount)) {
        int best = std::numeric_limits<int>::max();
        for (int i = 0; i < palette.size(); ++i) {
            if (const int d = distance(palette.at(i), color); d < best) {
                best = d;
                nearest[color] = static_cast<uchar>(i);
            }
        }
    }
    QImage reduced(source.size(), QImage::Format_Indexed8);
    reduced.setColorTable(palette);
    for (int y = 0; y < source.height(); ++y) {
        const auto *from = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        uchar *to = reduced.scanLine(y);
        for (int x = 0; x < source.width(); ++x)
            to[x] = nearest.value(from[x]);
    }
    return reduced;
}
