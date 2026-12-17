#pragma once

// Lissage du trait libre tracé à la souris : points trop proches écartés, tremblements
// moyennés, extrémités conservées.

#include <QList>
#include <QPainterPath>
#include <QPointF>

namespace StrokeSmoother {

QList<QPointF> smooth(const QList<QPointF> &points, double minDistance = 2.5, int passes = 3);
// Courbe continue passant au milieu de chaque segment.
QPainterPath path(const QList<QPointF> &points);

} // namespace StrokeSmoother
