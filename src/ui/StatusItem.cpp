#include "ui/StatusItem.h"

#include <QEnterEvent>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>

StatusItem::StatusItem(QWidget *parent)
    : QLabel(parent)
{
    setContentsMargins(8, 4, 8, 4);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.9);
    setFont(f);
    updateColor();
}

void StatusItem::setClickable(bool clickable)
{
    m_clickable = clickable;
    if (clickable)
        setCursor(Qt::PointingHandCursor);
    else
        unsetCursor();
    update();
}

QColor StatusItem::mutedColor()
{
    const QPalette app = QPalette();
    const QColor text = app.color(QPalette::WindowText);
    const QColor back = app.color(QPalette::Window);
    return QColor((text.red() + back.red()) / 2, (text.green() + back.green()) / 2, (text.blue() + back.blue()) / 2);
}

void StatusItem::changeEvent(QEvent *event)
{
    QLabel::changeEvent(event);
    const bool paletteChanged =
        event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange;
    if (paletteChanged && !m_updatingColor)
        updateColor();   // thème changé
}

void StatusItem::paintEvent(QPaintEvent *event)
{
    if (m_clickable && underMouse()) {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        QColor back = QPalette().color(QPalette::WindowText);
        back.setAlphaF(0.1f);
        painter.setBrush(back);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0, 1, 0, -1), 6, 6);
    }
    QLabel::paintEvent(event);
}

void StatusItem::enterEvent(QEnterEvent *event)
{
    QLabel::enterEvent(event);
    update();
}

void StatusItem::leaveEvent(QEvent *event)
{
    QLabel::leaveEvent(event);
    update();
}

void StatusItem::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_clickable && event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        event->accept();
        Q_EMIT clicked();
        return;
    }
    QLabel::mouseReleaseEvent(event);
}

void StatusItem::updateColor()
{
    QPalette pal = palette();
    pal.setColor(QPalette::WindowText, mutedColor());
    m_updatingColor = true;   // setPalette renvoie un PaletteChange
    setPalette(pal);
    m_updatingColor = false;
}
