#include "ui/MenuButton.h"

#include <QMenu>
#include <QPainter>

MenuButton::MenuButton(QMenu *menu, QWidget *parent)
    : QAbstractButton(parent)
    , m_menu(menu)
{
    setFixedSize(sizeHint());
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover);
    setToolTip(tr("Menu (Alt)"));
    setAccessibleName(tr("Menu"));
    connect(this, &QAbstractButton::pressed, this, &MenuButton::popup);
}

void MenuButton::popup()
{
    m_menu->popup(mapToGlobal(QPoint(0, height() + 2)));
    setDown(false);
}

void MenuButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QColor color = palette().color(QPalette::WindowText);
    if (underMouse()) {
        QColor back = color;
        back.setAlphaF(0.1f);
        painter.setPen(Qt::NoPen);
        painter.setBrush(back);
        painter.drawRoundedRect(rect(), 8, 8);
    } else {
        color.setAlphaF(0.7f);
    }
    painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap));
    const QPointF c = QRectF(rect()).center();
    for (qreal dy : {-4.5, 0.0, 4.5})
        painter.drawLine(c + QPointF(-6, dy), c + QPointF(6, dy));
}
