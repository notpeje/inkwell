#pragma once

// Image d'un fichier .excalidraw, pour l'aperçu d'une note.

#include <QColor>
#include <QImage>
#include <QString>

namespace DrawImage {

constexpr qint64 MaxFileSize = 16 * 1024 * 1024;
constexpr qint64 MaxPixels = 16 * 1024 * 1024;

// width : largeur demandée ; 0 : taille du dessin, au plus maxWidth. Image nulle si le
// fichier est illisible ou vide.
QImage render(const QString &path, int width, int maxWidth, bool dark, const QColor &paper);

} // namespace DrawImage
