#include "ui/MemoryIndicator.h"

#include <QFile>
#include <QLocale>

#include <unistd.h>

MemoryIndicator::MemoryIndicator(QWidget *parent)
    : StatusItem(parent)
{
    setToolTip(tr("Mémoire utilisée par Inkwell (résidente)"));
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &MemoryIndicator::refresh);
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
    StatusItem::showEvent(event);
    refresh();
    m_timer.start();
}

void MemoryIndicator::hideEvent(QHideEvent *event)
{
    StatusItem::hideEvent(event);
    m_timer.stop();   // fenêtre réduite ou cachée : plus de mesure
}
