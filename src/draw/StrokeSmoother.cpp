#include "draw/StrokeSmoother.h"

#include <QLineF>

namespace StrokeSmoother {

QList<QPointF> smooth(const QList<QPointF> &points, double minDistance, int passes)
{
    if (points.size() < 3)
        return points;
    QList<QPointF> kept{points.first()};
    for (const QPointF &p : points) {
        if (QLineF(kept.last(), p).length() >= minDistance)
            kept << p;
    }
    if (kept.last() != points.last())
        kept << points.last();
    for (int pass = 0; pass < passes; ++pass) {
        const QList<QPointF> before = kept;
        for (qsizetype i = 1; i + 1 < before.size(); ++i)
            kept[i] = (before[i - 1] + before[i] * 2 + before[i + 1]) / 4;
    }
    return kept;
}

QPainterPath path(const QList<QPointF> &points)
{
    QPainterPath path;
    if (points.isEmpty())
        return path;
    path.moveTo(points.first());
    if (points.size() == 1) {
        path.lineTo(points.first() + QPointF(0.01, 0));   // un simple point
        return path;
    }
    for (qsizetype i = 1; i + 1 < points.size(); ++i)
        path.quadTo(points[i], (points[i] + points[i + 1]) / 2);
    path.lineTo(points.last());
    return path;
}

} // namespace StrokeSmoother
