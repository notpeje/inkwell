#include "ui/StatusItem.h"

#include <QEnterEvent>
#include <QEvent>
#include <QMouseEvent>

StatusItem::StatusItem(QWidget *parent)
    : QLabel(parent)
{
    setContentsMargins(6, 0, 6, 0);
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
    setUnderline(false);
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

void StatusItem::enterEvent(QEnterEvent *event)
{
    QLabel::enterEvent(event);
    if (m_clickable)
        setUnderline(true);
}

void StatusItem::leaveEvent(QEvent *event)
{
    QLabel::leaveEvent(event);
    setUnderline(false);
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

void StatusItem::setUnderline(bool underline)
{
    QFont f = font();
    if (f.underline() == underline)
        return;
    f.setUnderline(underline);
    setFont(f);
}
