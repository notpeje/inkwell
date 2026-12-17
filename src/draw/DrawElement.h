#pragma once

// Un élément de dessin, au format d'Excalidraw.
//
// raw garde l'objet JSON d'origine : ce qu'Inkwell ne connaît pas (champs, types entiers)
// est réécrit tel quel, jamais perdu.

#include <QColor>
#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>

struct DrawElement
{
    enum class Type { Rectangle, Ellipse, Line, Arrow, Freedraw, Text, Unknown };

    Type type = Type::Unknown;
    QString id;
    QRectF rect;                 // position et taille, avant rotation
    double angle = 0;            // radians, autour du centre
    QList<QPointF> points;       // traits : relatifs à rect.topLeft()
    QColor stroke = QColor(0x1e, 0x1e, 0x1e);
    QColor fill;                 // invalide : transparent
    QString fillStyle = QStringLiteral("solid");
    QString strokeStyle = QStringLiteral("solid");
    double strokeWidth = 2;
    double roughness = 1;
    double opacity = 100;
    int seed = 1;
    bool rounded = false;
    QString text;
    double fontSize = 20;
    QString textAlign = QStringLiteral("left");
    QString containerId;         // texte écrit dans une forme
    QJsonObject raw;

    bool operator==(const DrawElement &) const = default;

    static DrawElement create(Type type);
    static DrawElement fromJson(const QJsonObject &object);
    QJsonObject toJson() const;

    bool isBox() const { return type == Type::Rectangle || type == Type::Ellipse; }
    bool isLinear() const { return type == Type::Line || type == Type::Arrow; }
    bool hasPoints() const { return isLinear() || type == Type::Freedraw; }

    // Points donnés en coordonnées de la feuille : recalcule rect et points.
    void setScenePoints(const QList<QPointF> &scenePoints);
    QList<QPointF> scenePoints() const;
    QPointF centre() const;
    // Boîte englobante, rotation comprise.
    QRectF bounds() const;
    // Remplace la taille d'un texte par celle de son contenu.
    void fitText();
    // Passe l'élément du cadre from au cadre to (déplacement et échelle).
    void mapRect(const QRectF &from, const QRectF &to);
};
