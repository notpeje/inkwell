#include "draw/DrawImage.h"

#include "draw/DrawRenderer.h"
#include "draw/DrawScene.h"

#include <QFileInfo>
#include <QPainter>

#include <algorithm>
#include <cmath>

QImage DrawImage::render(const QString &path, int width, int maxWidth, bool dark, const QColor &paper)
{
    DrawScene scene;
    QString error;
    if (QFileInfo(path).size() > MaxFileSize || !scene.load(path, &error) || scene.elements().isEmpty())
        return {};
    constexpr double margin = 12;
    const QRectF box = scene.bounds().adjusted(-margin, -margin, margin, margin);
    // Coordonnées démesurées d'un fichier piégé : pas de calcul dessus.
    if (!std::isfinite(box.width()) || !std::isfinite(box.height()) || box.width() > 1e6 || box.height() > 1e6)
        return {};
    const double wanted = std::clamp<double>(width > 0 ? width : box.width(), 1, std::max(1, maxWidth));
    double scale = wanted / box.width();
    const double pixels = box.width() * box.height() * scale * scale;
    if (pixels > double(MaxPixels))
        scale *= std::sqrt(double(MaxPixels) / pixels);
    QImage image(std::max(1, int(box.width() * scale)), std::max(1, int(box.height() * scale)),
                 QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};
    image.fill(paper);
    DrawRenderer renderer;
    renderer.setDark(dark);
    renderer.setPaper(paper);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(scale, scale);
    painter.translate(-box.topLeft());
    renderer.paint(painter, scene.elements());
    return image;
}
