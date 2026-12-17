#pragma once

// Tracé « fait main » : portage de rough.js 4.6 (Preet Shihn, licence MIT, voir
// resources/rough-LICENSE.txt), avec les réglages d'Excalidraw.
//
// Même graine, même tremblé : l'ordre des tirages aléatoires est celui de rough.js et ne
// doit pas changer, sinon les dessins existants bougeraient d'une version à l'autre.

#include <QList>
#include <QPainterPath>
#include <QPolygonF>

struct RoughOptions
{
    int seed = 1;
    double roughness = 1;             // 0 net, 1 fait main, 2 très tremblé
    double bowing = 1;
    double maxRandomnessOffset = 2;
    double curveFitting = 0.95;
    double curveStepCount = 9;
    double hachureGap = 8;
    double hachureAngle = -41;        // degrés
    bool preserveVertices = true;     // les coins restent joints
    bool multiStroke = true;          // chaque trait est passé deux fois
};

class RoughGenerator
{
public:
    explicit RoughGenerator(const RoughOptions &options);

    QPainterPath line(QPointF a, QPointF b);
    QPainterPath linearPath(const QList<QPointF> &points, bool close);
    QPainterPath rectangle(const QRectF &rect);
    QPainterPath roundedRectangle(const QRectF &rect, double radius);
    QPainterPath ellipse(const QRectF &rect);
    QPainterPath curve(const QList<QPointF> &points);
    QPainterPath hachure(const QPolygonF &polygon);

    // Prochain nombre de la suite, dans [0, 1[.
    double random();

private:
    double offset(double min, double max, double gain = 1);
    double offsetOpt(double x, double gain = 1) { return offset(-x, x, gain); }
    QPointF jitter(double x);

    void addLine(QPainterPath &path, QPointF a, QPointF b, bool overlay);
    void addDoubleLine(QPainterPath &path, QPointF a, QPointF b, bool filling = false);
    void addBezier(QPainterPath &path, QPointF from, QPointF c1, QPointF c2, QPointF to);
    void addSpline(QPainterPath &path, const QList<QPointF> &points);
    void addCurveWithOffset(QPainterPath &path, const QList<QPointF> &points, double amount);
    QList<QPointF> ellipsePoints(double increment, QPointF centre, double rx, double ry,
                                 double amount, double overlap);
    QList<QLineF> hachureLines(const QPolygonF &polygon);

    RoughOptions m_options;
    qint32 m_state;
};
