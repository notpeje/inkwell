#include "draw/RoughGenerator.h"

#include <QTransform>

#include <algorithm>
#include <cmath>
#include <numbers>

using std::numbers::pi;

RoughGenerator::RoughGenerator(const RoughOptions &options)
    : m_options(options), m_state(options.seed == 0 ? 1 : options.seed)
{
}

double RoughGenerator::random()
{
    // Math.imul : produit tronqué à 32 bits.
    m_state = static_cast<qint32>(static_cast<quint32>(m_state) * 48271u);
    return (m_state & 0x7fffffff) / 2147483648.0;
}

double RoughGenerator::offset(double min, double max, double gain)
{
    return m_options.roughness * gain * (random() * (max - min) + min);
}

// Les tirages se font toujours x puis y, en deux instructions : l'ordre d'évaluation des
// arguments d'une fonction n'est pas garanti en C++.
QPointF RoughGenerator::jitter(double x)
{
    const double dx = offsetOpt(x);
    const double dy = offsetOpt(x);
    return {dx, dy};
}

void RoughGenerator::addLine(QPainterPath &path, QPointF a, QPointF b, bool overlay)
{
    const QPointF d = b - a;
    const double lengthSq = d.x() * d.x() + d.y() * d.y();
    const double length = std::sqrt(lengthSq);
    double gain = 1;
    if (length > 500)
        gain = 0.4;
    else if (length >= 200)
        gain = -0.0016668 * length + 1.233334;

    double amount = m_options.maxRandomnessOffset;
    if (amount * amount * 100 > lengthSq)
        amount = length / 10;
    if (overlay)
        amount /= 2;

    const double diverge = 0.2 + random() * 0.2;
    const double bow = m_options.bowing * m_options.maxRandomnessOffset / 200;
    const double midX = offsetOpt(bow * d.y(), gain);
    const double midY = offsetOpt(-bow * d.x(), gain);
    const QPointF mid(midX, midY);
    const auto shake = [&] {
        const double x = offsetOpt(amount, gain);
        const double y = offsetOpt(amount, gain);
        return QPointF(x, y);
    };
    const bool keep = m_options.preserveVertices;

    path.moveTo(keep ? a : a + shake());
    const QPointF c1 = mid + a + d * diverge + shake();
    const QPointF c2 = mid + a + d * (2 * diverge) + shake();
    path.cubicTo(c1, c2, keep ? b : b + shake());
}

void RoughGenerator::addDoubleLine(QPainterPath &path, QPointF a, QPointF b, bool filling)
{
    addLine(path, a, b, false);
    if (m_options.multiStroke || filling)
        addLine(path, a, b, true);
}

void RoughGenerator::addBezier(QPainterPath &path, QPointF from, QPointF c1, QPointF c2, QPointF to)
{
    const double base = m_options.maxRandomnessOffset > 0 ? m_options.maxRandomnessOffset : 1;
    const bool keep = m_options.preserveVertices;
    for (int i = 0; i < (m_options.multiStroke ? 2 : 1); ++i) {
        const double amount = i == 0 ? base : base + 0.3;
        path.moveTo(i == 0 || keep ? from : from + jitter(base));
        const QPointF end = keep ? to : to + jitter(amount);
        const QPointF p1 = c1 + jitter(amount);
        const QPointF p2 = c2 + jitter(amount);
        path.cubicTo(p1, p2, end);
    }
}

// Courbe passant par les points ; le premier et le dernier ne servent qu'aux tangentes.
void RoughGenerator::addSpline(QPainterPath &path, const QList<QPointF> &p)
{
    if (p.size() == 3) {
        path.moveTo(p[1]);
        path.cubicTo(p[1], p[2], p[2]);
        return;
    }
    if (p.size() < 4)
        return;
    path.moveTo(p[1]);
    for (qsizetype i = 1; i + 2 < p.size(); ++i)
        path.cubicTo(p[i] + (p[i + 1] - p[i - 1]) / 6, p[i + 1] + (p[i] - p[i + 2]) / 6, p[i + 1]);
}

QPainterPath RoughGenerator::line(QPointF a, QPointF b)
{
    QPainterPath path;
    addDoubleLine(path, a, b);
    return path;
}

QPainterPath RoughGenerator::linearPath(const QList<QPointF> &points, bool close)
{
    QPainterPath path;
    for (qsizetype i = 0; i + 1 < points.size(); ++i)
        addDoubleLine(path, points[i], points[i + 1]);
    if (close && points.size() > 2)
        addDoubleLine(path, points.last(), points.first());
    return path;
}

QPainterPath RoughGenerator::rectangle(const QRectF &r)
{
    return linearPath({r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()}, true);
}

QPainterPath RoughGenerator::roundedRectangle(const QRectF &r, double radius)
{
    QPainterPath path;
    const QPointF dx(radius, 0), dy(0, radius);
    // Coin : courbe quadratique de contrôle « corner », convertie en cubique.
    const auto corner = [&](QPointF from, QPointF control, QPointF to) {
        addBezier(path, from, from + (control - from) * 2 / 3, to + (control - to) * 2 / 3, to);
    };
    addDoubleLine(path, r.topLeft() + dx, r.topRight() - dx);
    corner(r.topRight() - dx, r.topRight(), r.topRight() + dy);
    addDoubleLine(path, r.topRight() + dy, r.bottomRight() - dy);
    corner(r.bottomRight() - dy, r.bottomRight(), r.bottomRight() - dx);
    addDoubleLine(path, r.bottomRight() - dx, r.bottomLeft() + dx);
    corner(r.bottomLeft() + dx, r.bottomLeft(), r.bottomLeft() - dy);
    addDoubleLine(path, r.bottomLeft() - dy, r.topLeft() + dy);
    corner(r.topLeft() + dy, r.topLeft(), r.topLeft() + dx);
    return path;
}

QList<QPointF> RoughGenerator::ellipsePoints(double increment, QPointF centre, double rx, double ry,
                                             double amount, double overlap)
{
    const auto at = [&](double angle, double scale = 1) {
        return centre + QPointF(scale * rx * std::cos(angle), scale * ry * std::sin(angle));
    };
    QList<QPointF> points;
    if (m_options.roughness == 0) {
        increment /= 4;
        points << at(-increment);
        for (double angle = 0; angle <= 2 * pi; angle += increment)
            points << at(angle);
        points << at(0) << at(increment);
        return points;
    }
    const double start = offsetOpt(0.5) - pi / 2;
    points << jitter(amount) + at(start - increment, 0.9);
    for (double angle = start; angle < 2 * pi + start - 0.01; angle += increment)
        points << jitter(amount) + at(angle);
    points << jitter(amount) + at(start + 2 * pi + overlap * 0.5);
    points << jitter(amount) + at(start + overlap, 0.98);
    points << jitter(amount) + at(start + overlap * 0.5, 0.9);
    return points;
}

QPainterPath RoughGenerator::ellipse(const QRectF &r)
{
    double rx = r.width() / 2, ry = r.height() / 2;
    const double size = std::sqrt(2 * pi * std::sqrt((rx * rx + ry * ry) / 2));
    const double steps = std::ceil(std::max(m_options.curveStepCount,
                                            m_options.curveStepCount / std::sqrt(200.0) * size));
    const double increment = 2 * pi / steps;
    rx += offsetOpt(rx * (1 - m_options.curveFitting));
    ry += offsetOpt(ry * (1 - m_options.curveFitting));

    QPainterPath path;
    const double inner = offset(0.4, 1);
    const double overlap = increment * offset(0.1, inner);
    addSpline(path, ellipsePoints(increment, r.center(), rx, ry, 1, overlap));
    if (m_options.multiStroke && m_options.roughness != 0)
        addSpline(path, ellipsePoints(increment, r.center(), rx, ry, 1.5, 0));
    return path;
}

void RoughGenerator::addCurveWithOffset(QPainterPath &path, const QList<QPointF> &points, double amount)
{
    QList<QPointF> shaken;
    shaken << points.first() + jitter(amount) << points.first() + jitter(amount);
    for (qsizetype i = 1; i < points.size(); ++i)
        shaken << points[i] + jitter(amount);
    shaken << points.last() + jitter(amount);
    addSpline(path, shaken);
}

QPainterPath RoughGenerator::curve(const QList<QPointF> &points)
{
    QPainterPath path;
    if (points.size() < 2)
        return path;
    addCurveWithOffset(path, points, 1 + m_options.roughness * 0.2);
    if (m_options.multiStroke) {
        // Second passage avec sa propre suite : le premier ne doit pas être décalé.
        RoughOptions second = m_options;
        ++second.seed;
        RoughGenerator(second).addCurveWithOffset(path, points, 1.5 * (1 + m_options.roughness * 0.22));
    }
    return path;
}

// Balayage horizontal du polygone tourné : une ligne par pas, entre paires de côtés.
QList<QLineF> RoughGenerator::hachureLines(const QPolygonF &polygon)
{
    const double gap = std::max(m_options.hachureGap, 0.5);
    QTransform turn;
    turn.rotate(m_options.hachureAngle + 90);
    const QPolygonF turned = turn.map(polygon);
    const QTransform back = turn.inverted();
    const QRectF box = turned.boundingRect();

    if (m_options.roughness >= 1)
        random();   // tirage que rough.js consomme ici pour choisir son pas
    QList<QLineF> lines;
    for (double y = box.top(); y < box.bottom(); y += gap) {
        QList<double> cuts;
        for (qsizetype i = 0; i < turned.size(); ++i) {
            const QPointF a = turned[i], b = turned[(i + 1) % turned.size()];
            if ((a.y() <= y) != (b.y() <= y))
                cuts << a.x() + (y - a.y()) * (b.x() - a.x()) / (b.y() - a.y());
        }
        std::sort(cuts.begin(), cuts.end());
        for (qsizetype i = 0; i + 1 < cuts.size(); i += 2)
            lines << QLineF(back.map(QPointF(cuts[i], y)), back.map(QPointF(cuts[i + 1], y)));
    }
    return lines;
}

QPainterPath RoughGenerator::hachure(const QPolygonF &polygon)
{
    QPainterPath path;
    for (const QLineF &l : hachureLines(polygon))
        addDoubleLine(path, l.p1(), l.p2(), true);
    return path;
}
