#pragma once

// Dessine les éléments. Les tracés sont gardés d'un affichage à l'autre, en coordonnées
// locales : déplacer une forme ne recalcule rien et ne change pas son tremblé.

#include "draw/DrawElement.h"

#include <QHash>
#include <QPainterPath>

class QPainter;

class DrawRenderer
{
public:
    // visible : partie de la feuille à dessiner (nul : toute).
    void paint(QPainter &painter, const QList<DrawElement> &elements, const QRectF &visible = {},
               const QString &hiddenId = {});
    void paintElement(QPainter &painter, const DrawElement &element);

    // Feuille sombre : les couleurs sombres s'éclaircissent, la teinte reste.
    void setDark(bool dark) { m_dark = dark; }
    void setPaper(const QColor &color) { m_paper = color; }
    QColor paper() const { return m_paper; }
    QColor displayColor(const QColor &color) const;

    // Le point touche-t-il l'élément ? Une forme vide ne se prend que par son contour.
    static bool hit(const DrawElement &element, QPointF point, double tolerance);

    qsizetype cachedCount() const { return m_cache.size(); }

private:
    struct Shape
    {
        DrawElement key;         // élément sans position, pour savoir si le tracé est à jour
        QPainterPath outline;    // trait
        QPainterPath heads;      // pointes de flèche (trait toujours plein)
        QPainterPath hachure;    // remplissage hachuré
        QPainterPath area;       // remplissage uni, ou contours du texte
    };

    const Shape &shapeFor(const DrawElement &element);
    static Shape build(const DrawElement &element);

    QHash<QString, Shape> m_cache;
    bool m_dark = false;
    QColor m_paper = Qt::white;
};
