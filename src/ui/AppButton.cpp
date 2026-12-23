#include "ui/AppButton.h"

#include <QPainter>
#include <QPainterPath>

AppButton::AppButton(Icon icon, const QString &name, QWidget *parent)
    : QAbstractButton(parent)
    , m_icon(icon)
{
    setFixedSize(sizeHint());
    setCheckable(true);
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::NoFocus);
    setToolTip(name);
    setAccessibleName(name);
}

void AppButton::setBadge(int count)
{
    if (count == m_badge)
        return;
    m_badge = count;
    update();
}

void AppButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor accent = palette().color(QPalette::Highlight);
    QColor color = palette().color(QPalette::WindowText);
    if (isChecked() || underMouse()) {
        QColor back = isChecked() ? accent : color;
        back.setAlphaF(isChecked() ? 0.28f : 0.1f);
        painter.setPen(Qt::NoPen);
        painter.setBrush(back);
        painter.drawRoundedRect(rect(), 10, 10);
    }
    color.setAlphaF(isChecked() ? 1.0f : underMouse() ? 0.85f : 0.55f);
    painter.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    drawIcon(painter, QRectF(rect()).center());
    if (m_badge > 0) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0xff, 0xb8, 0x4d));
        painter.drawEllipse(QPointF(width() - 9, 9), 4.5, 4.5);
    }
}

void AppButton::drawIcon(QPainter &painter, const QPointF &c) const
{
    const auto at = [&c](qreal x, qreal y) { return c + QPointF(x, y); };
    switch (m_icon) {
    case Icon::Code:   // </>
        painter.drawPolyline(QPolygonF{at(-5, -5), at(-10, 0), at(-5, 5)});
        painter.drawPolyline(QPolygonF{at(5, -5), at(10, 0), at(5, 5)});
        painter.drawLine(at(2, -7), at(-2, 7));
        break;
    case Icon::Notebook:   // cahier : couverture, reliure, deux lignes
        painter.drawRoundedRect(QRectF(at(-7.5, -9), at(7.5, 9)), 2.5, 2.5);
        painter.drawLine(at(-3.5, -9), at(-3.5, 9));
        painter.drawLine(at(0, -4), at(4, -4));
        painter.drawLine(at(0, 0), at(4, 0));
        break;
    case Icon::Transfer:   // une flèche monte, l'autre descend
        painter.drawLine(at(-4.5, 8), at(-4.5, -8));
        painter.drawPolyline(QPolygonF{at(-8.5, -4), at(-4.5, -8), at(-0.5, -4)});
        painter.drawLine(at(4.5, -8), at(4.5, 8));
        painter.drawPolyline(QPolygonF{at(0.5, 4), at(4.5, 8), at(8.5, 4)});
        break;
    case Icon::Mail:   // enveloppe
        painter.drawRoundedRect(QRectF(at(-9.5, -7), at(9.5, 7)), 2.5, 2.5);
        painter.drawPolyline(QPolygonF{at(-8.5, -5.5), at(0, 1.5), at(8.5, -5.5)});
        break;
    }
}
