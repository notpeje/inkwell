#include "ui/PanelButton.h"

#include <QPainter>

PanelButton::PanelButton(Glyph glyph, const QString &toolTip, QWidget *parent)
    : QAbstractButton(parent)
    , m_glyph(glyph)
{
    setFixedSize(sizeHint());
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);
    setToolTip(toolTip);
    setAccessibleName(toolTip);
}

void PanelButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QColor color = palette().color(QPalette::WindowText);
    if (underMouse() || hasFocus()) {
        QColor back = color;
        back.setAlphaF(isDown() ? 0.18f : 0.1f);
        painter.setPen(Qt::NoPen);
        painter.setBrush(back);
        painter.drawRoundedRect(rect(), 7, 7);
    } else {
        color.setAlphaF(0.6f);
    }
    painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    const QPointF c = QRectF(rect()).center();
    switch (m_glyph) {
    case Glyph::Close:
        painter.drawLine(c + QPointF(-4, -4), c + QPointF(4, 4));
        painter.drawLine(c + QPointF(-4, 4), c + QPointF(4, -4));
        break;
    case Glyph::Refresh: {
        // Cercle ouvert en haut à droite, pointe au bout.
        const QRectF circle(c.x() - 5, c.y() - 5, 10, 10);
        painter.drawArc(circle, 30 * 16, 290 * 16);
        const QPointF tip(c.x() + 5, c.y() - 2.5);
        painter.drawPolyline(QPolygonF{tip + QPointF(0, -3.5), tip, tip + QPointF(-3.5, 0)});
        break;
    }
    case Glyph::Up:
        painter.drawLine(c + QPointF(0, 5), c + QPointF(0, -5));
        painter.drawPolyline(QPolygonF{c + QPointF(-4, -1), c + QPointF(0, -5), c + QPointF(4, -1)});
        break;
    }
}
