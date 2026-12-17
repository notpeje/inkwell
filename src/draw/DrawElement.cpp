#include "draw/DrawElement.h"

#include "draw/HandFont.h"

#include <QDateTime>
#include <QJsonArray>
#include <QPolygonF>
#include <QRandomGenerator>
#include <QTransform>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

struct TypeName { DrawElement::Type type; QLatin1StringView name; };
constexpr TypeName typeNames[] = {
    {DrawElement::Type::Rectangle, QLatin1StringView("rectangle")},
    {DrawElement::Type::Ellipse, QLatin1StringView("ellipse")},
    {DrawElement::Type::Line, QLatin1StringView("line")},
    {DrawElement::Type::Arrow, QLatin1StringView("arrow")},
    {DrawElement::Type::Freedraw, QLatin1StringView("freedraw")},
    {DrawElement::Type::Text, QLatin1StringView("text")},
};

int randomSeed()
{
    return QRandomGenerator::global()->bounded(1, 2147483647);
}

QColor colorFrom(const QJsonValue &value, const QColor &fallback)
{
    const QString name = value.toString();
    if (name.isEmpty())
        return fallback;
    if (name == QLatin1StringView("transparent"))
        return {};
    return QColor::fromString(name);
}

QString colorName(const QColor &color)
{
    return color.isValid() ? color.name() : QStringLiteral("transparent");
}

// Réécrit un champ seulement s'il a changé : le reste du fichier demeure identique.
void put(QJsonObject &object, const QString &key, const QJsonValue &value)
{
    if (object.value(key) != value)
        object.insert(key, value);
}

} // namespace

DrawElement DrawElement::create(Type type)
{
    DrawElement e;
    e.type = type;
    e.id = QUuid::createUuid().toString(QUuid::Id128);
    e.seed = randomSeed();
    e.rounded = type == Type::Rectangle || e.isLinear();
    // Champs attendus par Excalidraw, qu'Inkwell ne modifie pas ensuite.
    e.raw = QJsonObject{
        {QStringLiteral("groupIds"), QJsonArray()},
        {QStringLiteral("frameId"), QJsonValue::Null},
        {QStringLiteral("boundElements"), QJsonArray()},
        {QStringLiteral("link"), QJsonValue::Null},
        {QStringLiteral("locked"), false},
        {QStringLiteral("isDeleted"), false},
        {QStringLiteral("version"), 1},
        {QStringLiteral("versionNonce"), randomSeed()},
        {QStringLiteral("updated"), QDateTime::currentMSecsSinceEpoch()},
    };
    if (e.isLinear()) {
        e.raw[QStringLiteral("startBinding")] = QJsonValue::Null;
        e.raw[QStringLiteral("endBinding")] = QJsonValue::Null;
        e.raw[QStringLiteral("startArrowhead")] = QJsonValue::Null;
        e.raw[QStringLiteral("endArrowhead")]
            = type == Type::Arrow ? QJsonValue(QStringLiteral("arrow")) : QJsonValue(QJsonValue::Null);
    } else if (type == Type::Freedraw) {
        e.raw[QStringLiteral("pressures")] = QJsonArray();
        e.raw[QStringLiteral("simulatePressure")] = true;
    } else if (type == Type::Text) {
        e.raw[QStringLiteral("fontFamily")] = 1;   // Virgil
        e.raw[QStringLiteral("lineHeight")] = HandFont::LineHeight;
        e.raw[QStringLiteral("autoResize")] = true;
    }
    return e;
}

DrawElement DrawElement::fromJson(const QJsonObject &o)
{
    DrawElement e;
    e.raw = o;
    e.id = o[QLatin1StringView("id")].toString();
    if (o[QLatin1StringView("isDeleted")].toBool())
        return e;   // gardé dans le fichier, jamais dessiné
    const QString name = o[QLatin1StringView("type")].toString();
    for (const TypeName &t : typeNames) {
        if (t.name == name)
            e.type = t.type;
    }
    if (e.type == Type::Unknown)
        return e;

    const auto number = [&](const char *key, double fallback) {
        return o[QLatin1StringView(key)].toDouble(fallback);
    };
    e.rect = QRectF(number("x", 0), number("y", 0), number("width", 0), number("height", 0));
    e.angle = number("angle", 0);
    e.stroke = colorFrom(o[QLatin1StringView("strokeColor")], e.stroke);
    e.fill = colorFrom(o[QLatin1StringView("backgroundColor")], {});
    e.fillStyle = o[QLatin1StringView("fillStyle")].toString(e.fillStyle);
    e.strokeStyle = o[QLatin1StringView("strokeStyle")].toString(e.strokeStyle);
    e.strokeWidth = number("strokeWidth", 2);
    e.roughness = number("roughness", 1);
    e.opacity = number("opacity", 100);
    e.seed = o[QLatin1StringView("seed")].toInt(1);
    e.rounded = o[QLatin1StringView("roundness")].isObject();
    if (e.hasPoints()) {
        for (const QJsonValue &p : o[QLatin1StringView("points")].toArray())
            e.points << QPointF(p[0].toDouble(), p[1].toDouble());
    } else if (e.type == Type::Text) {
        e.text = o[QLatin1StringView("text")].toString();
        e.fontSize = number("fontSize", 20);
        e.textAlign = o[QLatin1StringView("textAlign")].toString(e.textAlign);
        e.containerId = o[QLatin1StringView("containerId")].toString();
    }
    return e;
}

QJsonObject DrawElement::toJson() const
{
    if (type == Type::Unknown)
        return raw;
    QJsonObject o = raw;
    for (const TypeName &t : typeNames) {
        if (t.type == type)
            put(o, QStringLiteral("type"), QString(t.name));
    }
    put(o, QStringLiteral("id"), id);
    put(o, QStringLiteral("x"), rect.x());
    put(o, QStringLiteral("y"), rect.y());
    put(o, QStringLiteral("width"), rect.width());
    put(o, QStringLiteral("height"), rect.height());
    put(o, QStringLiteral("angle"), angle);
    if (colorFrom(raw[QLatin1StringView("strokeColor")], {}) != stroke || !raw.contains(QLatin1StringView("strokeColor")))
        put(o, QStringLiteral("strokeColor"), colorName(stroke));
    if (colorFrom(raw[QLatin1StringView("backgroundColor")], {}) != fill || !raw.contains(QLatin1StringView("backgroundColor")))
        put(o, QStringLiteral("backgroundColor"), colorName(fill));
    put(o, QStringLiteral("fillStyle"), fillStyle);
    put(o, QStringLiteral("strokeStyle"), strokeStyle);
    put(o, QStringLiteral("strokeWidth"), strokeWidth);
    put(o, QStringLiteral("roughness"), roughness);
    put(o, QStringLiteral("opacity"), opacity);
    put(o, QStringLiteral("seed"), seed);
    if (rounded != raw[QLatin1StringView("roundness")].isObject() || !raw.contains(QLatin1StringView("roundness"))) {
        // 3 : rayon fixe des rectangles ; 2 : courbe des traits.
        o[QStringLiteral("roundness")] = rounded
            ? QJsonValue(QJsonObject{{QStringLiteral("type"), isLinear() ? 2 : 3}})
            : QJsonValue(QJsonValue::Null);
    }
    if (hasPoints()) {
        QJsonArray array;
        for (const QPointF &p : points)
            array << QJsonArray{p.x(), p.y()};
        put(o, QStringLiteral("points"), array);
    } else if (type == Type::Text) {
        if (raw[QLatin1StringView("text")].toString() != text || !raw.contains(QLatin1StringView("text"))) {
            o[QStringLiteral("text")] = text;
            o[QStringLiteral("originalText")] = text;
        }
        put(o, QStringLiteral("fontSize"), fontSize);
        put(o, QStringLiteral("textAlign"), textAlign);
        if (!raw.contains(QLatin1StringView("verticalAlign")))
            o[QStringLiteral("verticalAlign")]
                = containerId.isEmpty() ? QStringLiteral("top") : QStringLiteral("middle");
        put(o, QStringLiteral("containerId"),
            containerId.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(containerId));
    }
    return o;
}

void DrawElement::setScenePoints(const QList<QPointF> &scenePoints)
{
    if (scenePoints.isEmpty())
        return;
    const QPointF origin = scenePoints.first();
    points.clear();
    for (const QPointF &p : scenePoints)
        points << p - origin;
    rect = QRectF(origin, QPolygonF(points).boundingRect().size());
}

QList<QPointF> DrawElement::scenePoints() const
{
    QList<QPointF> result;
    for (const QPointF &p : points)
        result << p + rect.topLeft();
    return result;
}

QPointF DrawElement::centre() const
{
    if (hasPoints())
        return QPolygonF(points).boundingRect().center() + rect.topLeft();
    return rect.center();
}

QRectF DrawElement::bounds() const
{
    const QRectF box = hasPoints() ? QPolygonF(points).boundingRect().translated(rect.topLeft())
                                   : rect.normalized();
    if (angle == 0)
        return box;
    QTransform turn;
    turn.translate(box.center().x(), box.center().y());
    turn.rotateRadians(angle);
    turn.translate(-box.center().x(), -box.center().y());
    return turn.mapRect(box);
}

void DrawElement::fitText()
{
    rect.setSize(HandFont::textSize(text, fontSize));
}

void DrawElement::mapRect(const QRectF &from, const QRectF &to)
{
    // Cadre plat (trait horizontal) : pas d'échelle possible sur cet axe.
    const double sx = from.width() > 0 ? to.width() / from.width() : 1;
    const double sy = from.height() > 0 ? to.height() / from.height() : 1;
    const auto map = [&](QPointF p) {
        return QPointF(to.x() + (p.x() - from.x()) * sx, to.y() + (p.y() - from.y()) * sy);
    };
    if (hasPoints()) {
        QList<QPointF> moved = scenePoints();
        for (QPointF &p : moved)
            p = map(p);
        setScenePoints(moved);
    } else if (type == Type::Text) {
        fontSize = std::max(4.0, fontSize * std::sqrt(std::abs(sx * sy)));
        rect.moveTopLeft(map(rect.topLeft()));
        fitText();
    } else {
        rect = QRectF(map(rect.topLeft()), map(rect.bottomRight())).normalized();
    }
}
