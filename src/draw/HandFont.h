#pragma once

// Police manuscrite des dessins (Virgil, celle d'Excalidraw, licence OFL), embarquée dans
// l'exécutable et chargée au premier texte.

#include <QFont>
#include <QPainterPath>
#include <QSizeF>

namespace HandFont {

inline constexpr double LineHeight = 1.25;   // comme Excalidraw

QFont font(double pixelSize);
QSizeF textSize(const QString &text, double pixelSize);
// Contours du texte dans une boîte de largeur width, une ligne par « \n ».
QPainterPath textPath(const QString &text, double pixelSize, double width, Qt::Alignment align);

} // namespace HandFont
