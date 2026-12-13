#include "ui/MemoryIndicator.h"

#include <QEvent>
#include <QFile>
#include <QLocale>

#include <unistd.h>

MemoryIndicator::MemoryIndicator(QWidget *parent)
    : QLabel(parent)
{
    setToolTip(tr("Mémoire utilisée par Inkwell (résidente)"));
    setContentsMargins(4, 0, 6, 0);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.9);
    setFont(f);
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &MemoryIndicator::refresh);
    updateColor();
    refresh();
}

qint64 MemoryIndicator::residentBytes()
{
    // statm : taille totale, puis pages résidentes.
    QFile file(QStringLiteral("/proc/self/statm"));
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    const QList<QByteArray> fields = file.readAll().split(' ');
    bool ok = false;
    const qint64 pages = fields.size() > 1 ? fields.at(1).toLongLong(&ok) : 0;
    const long pageSize = sysconf(_SC_PAGESIZE);
    return ok && pageSize > 0 ? pages * pageSize : -1;
}

QString MemoryIndicator::format(qint64 bytes)
{
    const double mb = bytes / (1024.0 * 1024.0);
    if (mb >= 1024)
        return tr("%1 Go").arg(QLocale().toString(mb / 1024, 'f', 1));
    return tr("%1 Mo").arg(qRound(mb));
}

void MemoryIndicator::refresh()
{
    const qint64 bytes = residentBytes();
    if (bytes < 0) {
        hide();   // mesure impossible (hors Linux) : rien à montrer
        return;
    }
    setText(format(bytes));
}

void MemoryIndicator::showEvent(QShowEvent *event)
{
    QLabel::showEvent(event);
    refresh();
    m_timer.start();
}

void MemoryIndicator::hideEvent(QHideEvent *event)
{
    QLabel::hideEvent(event);
    m_timer.stop();   // fenêtre réduite ou cachée : plus de mesure
}

void MemoryIndicator::changeEvent(QEvent *event)
{
    QLabel::changeEvent(event);
    const bool paletteChanged =
        event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange;
    if (paletteChanged && !m_updatingColor)
        updateColor();   // thème changé
}

void MemoryIndicator::updateColor()
{
    // Couleur estompée calculée depuis la palette de l'application (thème courant).
    const QPalette app = QPalette();
    const QColor text = app.color(QPalette::WindowText);
    const QColor back = app.color(QPalette::Window);
    QPalette pal = palette();
    pal.setColor(QPalette::WindowText, QColor((text.red() + back.red()) / 2, (text.green() + back.green()) / 2,
                                              (text.blue() + back.blue()) / 2));
    m_updatingColor = true;
    setPalette(pal);
    m_updatingColor = false;
}
