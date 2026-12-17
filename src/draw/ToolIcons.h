#pragma once

// Icônes de la barre d'outils, dessinées à la volée dans la couleur du thème.

#include "draw/DrawCanvas.h"

#include <QIcon>

namespace ToolIcons {

QIcon tool(DrawCanvas::Tool tool, const QColor &ink);
QIcon stroke(const QColor &color);
QIcon fill(const QColor &color, const QColor &ink);   // couleur invalide : sans fond
QIcon width(double width, const QColor &ink);
QIcon hachure(const QColor &ink);
QIcon paper(const QColor &ink);
QIcon menu(const QColor &ink);
QIcon more(const QColor &ink);

} // namespace ToolIcons
