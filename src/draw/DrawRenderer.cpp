#include "draw/DrawRenderer.h"

#include "draw/HandFont.h"
#include "draw/RoughGenerator.h"
#include "draw/StrokeSmoother.h"

#include <QLineF>
#include <QPainter>
#include <QPainterPathStroker>
#include <QSet>
#include <QtMath>

#include <algorithm>
#include <cmath>

using Type = DrawElement::Type;

namespace {

constexpr double ArrowSize = 25;    // px ; 20° de part et d'autre, comme Excalidraw
constexpr double ArrowAngle = 20;

double cornerRadius(const DrawElement &e)
{
    const double side = std::min(e.rect.width(), e.rect.height());
    return e.rounded ? std::min(side * 0.25, 32.0) : 0;
}

// Les petites formes tremblent moins (règle d'Excalidraw).
double roughnessFor(const DrawElement &e)
{
    const double longest = std::max(e.rect.width(), e.rect.height());
    const double shortest = std::min(e.rect.width(), e.rect.height());
    if ((shortest >= 20 && longest >= 50) || (shortest >= 15 && e.rounded && e.type == Type::Rectangle)
        || (e.isLinear() && longest >= 50))
        return e.roughness;
    return std::min(e.roughness / (longest < 10 ? 3 : 2), 2.5);
}

// Forme exacte, en coordonnées locales.
QPainterPath cleanPath(const DrawElement &e)
{
    const QRectF box(QPointF(0, 0), e.rect.size());
    QPainterPath path;
    switch (e.type) {
    case Type::Rectangle:
        path.addRoundedRect(box, cornerRadius(e), cornerRadius(e));
        break;
    case Type::Ellipse:
        path.addEllipse(box);
        break;
    case Type::Line:
    case Type::Arrow:
    case Type::Freedraw:
        path = StrokeSmoother::path(e.points);
        if (e.isLinear() && !e.rounded) {
            path = QPainterPath();
            path.addPolygon(QPolygonF(e.points));
        }
        break;
    case Type::Text:
        path.addRect(box);
        break;
    case Type::Unknown:
        break;
    }
    return path;
}

bool isClosed(const DrawElement &e)
{
    return e.points.size() > 3 && QLineF(e.points.first(), e.points.last()).length() < 8;
}

// Pointe au premier ou au dernier point : elle suit la courbe, pas la corde.
void addArrowhead(QPainterPath &path, const RoughOptions &options, const DrawElement &e, bool atEnd)
{
    QList<QPointF> points = e.points;
    if (atEnd)
        std::reverse(points.begin(), points.end());
    const QPointF tip = points[0], next = points[1];
    const double segment = QLineF(tip, next).length();
    if (segment < 1)
        return;
    QPointF from = next;
    if (e.rounded && points.size() > 2) {
        // Point à 30 % du bout sur le dernier tronçon de la courbe (voir addSpline).
        QPainterPath last(tip);
        last.cubicTo(tip + (next - tip) / 6, next + (tip - points[2]) / 6, next);
        from = last.pointAtPercent(0.3);
    }
    QLineF wing(tip, from);
    wing.setLength(std::min(ArrowSize, segment / 2));
    for (const double side : {-ArrowAngle, ArrowAngle}) {
        QLineF l = wing;
        l.setAngle(wing.angle() + side);
        path.addPath(RoughGenerator(options).line(l.p2(), l.p1()));
    }
}

} // namespace

DrawRenderer::Shape DrawRenderer::build(const DrawElement &e)
{
    Shape shape;
    if (e.type == Type::Text) {
        const Qt::Alignment align = e.textAlign == QLatin1StringView("center") ? Qt::AlignHCenter
            : e.textAlign == QLatin1StringView("right") ? Qt::AlignRight : Qt::AlignLeft;
        shape.area = HandFont::textPath(e.text, e.fontSize, e.rect.width(), align);
        return shape;
    }
    RoughOptions options;
    options.seed = e.seed;
    options.roughness = roughnessFor(e);
    options.preserveVertices = e.roughness < 2;
    options.multiStroke = e.strokeStyle == QLatin1StringView("solid");
    options.hachureGap = e.strokeWidth * 4;
    const QRectF box(QPointF(0, 0), e.rect.size());

    if (e.type == Type::Freedraw) {
        shape.outline = StrokeSmoother::path(e.points);
        return shape;
    }
    if (e.type == Type::Ellipse)
        options.curveFitting = 1;
    RoughGenerator rough(options);
    switch (e.type) {
    case Type::Rectangle:
        shape.outline = e.rounded ? rough.roundedRectangle(box, cornerRadius(e)) : rough.rectangle(box);
        break;
    case Type::Ellipse:
        shape.outline = rough.ellipse(box);
        break;
    case Type::Line:
    case Type::Arrow: {
        if (e.points.size() < 2)
            return shape;
        shape.outline = e.rounded ? rough.curve(e.points) : rough.linearPath(e.points, false);
        RoughOptions head = options;
        head.roughness = std::min(1.0, options.roughness);
        head.multiStroke = true;
        if (e.raw[QLatin1StringView("endArrowhead")].isString())
            addArrowhead(shape.heads, head, e, true);
        if (e.raw[QLatin1StringView("startArrowhead")].isString())
            addArrowhead(shape.heads, head, e, false);
        break;
    }
    default:
        break;
    }
    if (e.fill.isValid() && (e.isBox() || isClosed(e))) {
        const QPainterPath clean = cleanPath(e);
        if (e.fillStyle == QLatin1StringView("solid"))
            shape.area = clean;
        else
            shape.hachure = rough.hachure(clean.toFillPolygon());
    }
    return shape;
}

const DrawRenderer::Shape &DrawRenderer::shapeFor(const DrawElement &element)
{
    DrawElement key = element;
    key.rect.moveTopLeft({0, 0});
    key.angle = 0;
    Shape &shape = m_cache[element.id];
    if (shape.key != key) {
        shape = build(key);
        shape.key = key;
    }
    return shape;
}

QColor DrawRenderer::displayColor(const QColor &color) const
{
    if (!m_dark || !color.isValid())
        return color;
    float h, s, l, a;
    color.getHslF(&h, &s, &l, &a);
    // Un pastel est très saturé au sens TSL : assombri tel quel, il deviendrait criard.
    const float calm = l > 0.7f ? 0.45f : 0.85f;
    return QColor::fromHslF(h, s * calm, 0.18f + (1 - l) * 0.74f, a);
}

void DrawRenderer::paintElement(QPainter &painter, const DrawElement &e)
{
    if (e.type == Type::Unknown)
        return;
    const Shape &shape = shapeFor(e);
    painter.save();
    if (e.angle != 0) {
        const QPointF c = e.centre();
        painter.translate(c);
        painter.rotate(qRadiansToDegrees(e.angle));
        painter.translate(-c);
    }
    painter.translate(e.rect.topLeft());
    painter.setOpacity(painter.opacity() * e.opacity / 100);

    const QColor stroke = displayColor(e.stroke);
    const QColor fill = displayColor(e.fill);
    if (!shape.area.isEmpty())
        painter.fillPath(shape.area, e.type == Type::Text ? stroke : fill);
    if (!shape.hachure.isEmpty())
        painter.strokePath(shape.hachure, QPen(fill, e.strokeWidth / 2, Qt::SolidLine, Qt::RoundCap));
    if (stroke.isValid() && e.type != Type::Text) {
        const double width = e.type == Type::Freedraw ? e.strokeWidth * 1.6 : e.strokeWidth;
        QPen pen(stroke, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.strokePath(shape.heads, pen);
        if (e.strokeStyle == QLatin1StringView("dashed"))
            pen.setDashPattern({8 / width, (8 + width) / width});
        else if (e.strokeStyle == QLatin1StringView("dotted"))
            pen.setDashPattern({1.5 / width, (6 + width) / width});
        painter.strokePath(shape.outline, pen);
    }
    painter.restore();
}

void DrawRenderer::paint(QPainter &painter, const QList<DrawElement> &elements, const QRectF &visible,
                         const QString &hiddenId)
{
    for (const DrawElement &e : elements) {
        // Marge : épaisseur, tremblé et pointes dépassent du cadre.
        const bool outside = !visible.isNull() && !visible.intersects(e.bounds().adjusted(-40, -40, 40, 40));
        if (e.id != hiddenId && !outside)
            paintElement(painter, e);
    }
    // Tracés d'éléments disparus.
    if (m_cache.size() > 2 * elements.size() + 16) {
        QSet<QString> alive;
        for (const DrawElement &e : elements)
            alive << e.id;
        m_cache.removeIf([&](const auto &it) { return !alive.contains(it.key()); });
    }
}

bool DrawRenderer::hit(const DrawElement &e, QPointF point, double tolerance)
{
    if (e.type == Type::Unknown)
        return false;
    if (e.angle != 0) {
        const QPointF c = e.centre();
        const QPointF d = point - c;
        const double cos = std::cos(-e.angle), sin = std::sin(-e.angle);
        point = c + QPointF(d.x() * cos - d.y() * sin, d.x() * sin + d.y() * cos);
    }
    const QPointF local = point - e.rect.topLeft();
    const QPainterPath path = cleanPath(e);
    if (e.type == Type::Text)
        return path.boundingRect().contains(local);
    if (e.isBox() && e.fill.isValid() && path.contains(local))
        return true;
    QPainterPathStroker stroker;
    stroker.setWidth(e.strokeWidth + 2 * tolerance);
    return stroker.createStroke(path).contains(local);
}
