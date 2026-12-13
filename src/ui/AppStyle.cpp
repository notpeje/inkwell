#include "ui/AppStyle.h"

#include <QPainter>
#include <QStyleFactory>
#include <QStyleOption>

#include <algorithm>

AppStyle::AppStyle()
    : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))   // le proxy possède Fusion
{
}

void AppStyle::drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                             const QWidget *widget) const
{
    if (element != PE_IndicatorTabClose) {
        QProxyStyle::drawPrimitive(element, option, painter, widget);
        return;
    }

    const bool hovered = option->state & State_Raised;    // souris sur le bouton
    const bool pressed = option->state & State_Sunken;
    const bool current = option->state & State_Selected;  // onglet courant
    QColor color = option->palette.color(QPalette::WindowText);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (hovered || pressed) {
        QColor back = color;
        back.setAlphaF(pressed ? 0.25f : 0.14f);
        painter->setPen(Qt::NoPen);
        painter->setBrush(back);
        painter->drawRoundedRect(QRectF(option->rect).adjusted(1, 1, -1, -1), 3, 3);
    } else {
        // Estompée au repos, à peine visible sur les onglets d'arrière-plan.
        color.setAlphaF(current ? 0.55f : 0.3f);
    }

    const qreal half = std::min(option->rect.width(), option->rect.height()) * 0.2;
    const QPointF c = QRectF(option->rect).center();
    painter->setPen(QPen(color, 1.3, Qt::SolidLine, Qt::RoundCap));
    painter->drawLine(c + QPointF(-half, -half), c + QPointF(half, half));
    painter->drawLine(c + QPointF(-half, half), c + QPointF(half, -half));
    painter->restore();
}
