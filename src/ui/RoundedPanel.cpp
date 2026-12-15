#include "ui/RoundedPanel.h"

#include <QEvent>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>

void RoundedPanel::install(QWidget *panel, QPalette::ColorRole role)
{
    if (role != QPalette::NoRole) {
        panel->setBackgroundRole(role);
        panel->setAutoFillBackground(true);
    }
    for (Qt::Corner corner : {Qt::TopLeftCorner, Qt::TopRightCorner, Qt::BottomLeftCorner, Qt::BottomRightCorner})
        new RoundedPanel(panel, corner);   // enfant Qt du panneau
}

QColor RoundedPanel::backdrop()
{
    const QColor window = QGuiApplication::palette().color(QPalette::Window);
    return window.lightness() < 128 ? window.darker(114) : window.darker(105);
}

RoundedPanel::RoundedPanel(QWidget *panel, Qt::Corner corner)
    : QWidget(panel)
    , m_corner(corner)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    resize(Radius, Radius);
    panel->installEventFilter(this);
    place();
    show();
}

void RoundedPanel::place()
{
    const QWidget *panel = parentWidget();
    const bool right = m_corner == Qt::TopRightCorner || m_corner == Qt::BottomRightCorner;
    const bool bottom = m_corner == Qt::BottomLeftCorner || m_corner == Qt::BottomRightCorner;
    move(right ? panel->width() - Radius : 0, bottom ? panel->height() - Radius : 0);
    raise();
}

bool RoundedPanel::eventFilter(QObject *watched, QEvent *event)
{
    // Show : les enfants ajoutés depuis passeraient sinon par-dessus.
    if (watched == parentWidget() && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        place();
    return QWidget::eventFilter(watched, event);
}

void RoundedPanel::paintEvent(QPaintEvent *)
{
    const bool right = m_corner == Qt::TopRightCorner || m_corner == Qt::BottomRightCorner;
    const bool bottom = m_corner == Qt::BottomLeftCorner || m_corner == Qt::BottomRightCorner;
    QPainterPath square;
    square.addRect(rect());
    QPainterPath disc;
    disc.addEllipse(QPointF(right ? 0 : Radius, bottom ? 0 : Radius), Radius, Radius);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(square.subtracted(disc), backdrop());
}
