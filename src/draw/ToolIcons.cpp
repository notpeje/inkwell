#include "draw/ToolIcons.h"

#include <QPainter>
#include <QPainterPath>

namespace {

// Dessin sur une grille de 24 × 24, rendu au triple pour les écrans denses.
template<typename Draw> QIcon render(const QColor &ink, Draw draw)
{
    QPixmap pixmap(72, 72);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(3, 3);
    painter.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    draw(painter);
    painter.end();
    return QIcon(pixmap);
}

} // namespace

namespace ToolIcons {

QIcon tool(DrawCanvas::Tool tool, const QColor &ink)
{
    using Tool = DrawCanvas::Tool;
    return render(ink, [&](QPainter &p) {
        switch (tool) {
        case Tool::Select:
            p.drawPolygon(QPolygonF({{6, 4}, {18.5, 11}, {12.8, 12.8}, {10, 18.5}}));
            break;
        case Tool::Rectangle: p.drawRoundedRect(QRectF(4, 6, 16, 12), 2.5, 2.5); break;
        case Tool::Ellipse: p.drawEllipse(QRectF(4, 5.5, 16, 13)); break;
        case Tool::Line: p.drawLine(QPointF(5, 18), QPointF(19, 6)); break;
        case Tool::Arrow:
            p.drawLine(QPointF(4, 12), QPointF(20, 12));
            p.drawPolyline(QPolygonF({{14.5, 7}, {20, 12}, {14.5, 17}}));
            break;
        case Tool::Pencil:
            p.drawPolygon(QPolygonF({{5, 19}, {6, 15}, {16, 5}, {19, 8}, {9, 18}}));
            p.drawLine(QPointF(14, 7), QPointF(17, 10));
            break;
        case Tool::Text:
            p.drawPolyline(QPolygonF({{6, 8}, {6, 5.5}, {18, 5.5}, {18, 8}}));
            p.drawLine(QPointF(12, 5.5), QPointF(12, 18.5));
            p.drawLine(QPointF(9.5, 18.5), QPointF(14.5, 18.5));
            break;
        }
    });
}

QIcon stroke(const QColor &color)
{
    return render(color, [&](QPainter &p) {
        p.setBrush(color);
        p.drawEllipse(QRectF(6, 6, 12, 12));
    });
}

QIcon fill(const QColor &color, const QColor &ink)
{
    return render(ink, [&](QPainter &p) {
        p.setPen(QPen(ink, 1));
        if (color.isValid())
            p.setBrush(color);
        p.drawRoundedRect(QRectF(5.5, 5.5, 13, 13), 3, 3);
        if (!color.isValid())
            p.drawLine(QPointF(7, 17), QPointF(17, 7));
    });
}

QIcon width(double width, const QColor &ink)
{
    return render(ink, [&](QPainter &p) {
        p.setPen(QPen(ink, width, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(6, 12), QPointF(18, 12));
    });
}

QIcon hachure(const QColor &ink)
{
    return render(ink, [&](QPainter &p) {
        p.setPen(QPen(ink, 1.2));
        QPainterPath box;
        box.addRoundedRect(QRectF(5, 5, 14, 14), 3, 3);
        p.drawPath(box);
        p.setClipPath(box);
        for (int x = -10; x < 20; x += 4)
            p.drawLine(QPointF(x + 5, 19), QPointF(x + 19, 5));
    });
}

QIcon paper(const QColor &ink)
{
    return render(ink, [&](QPainter &p) {
        p.drawEllipse(QRectF(5, 5, 14, 14));
        p.setBrush(ink);
        p.drawChord(QRectF(5, 5, 14, 14), 90 * 16, 180 * 16);
    });
}

QIcon menu(const QColor &ink)
{
    return render(ink, [&](QPainter &p) {
        for (const double y : {7.0, 12.0, 17.0})
            p.drawLine(QPointF(5, y), QPointF(19, y));
    });
}

QIcon more(const QColor &ink)
{
    return render(ink, [](QPainter &p) {
        for (const double x : {7.0, 13.0})
            p.drawPolyline(QPolygonF({{x, 7}, {x + 5, 12}, {x, 17}}));
    });
}

} // namespace ToolIcons
