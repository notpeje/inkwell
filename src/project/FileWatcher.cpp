#include "project/FileWatcher.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QTimer>

#include <utility>

FileWatcher::FileWatcher(QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(100);
    connect(m_timer, &QTimer::timeout, this, &FileWatcher::checkPending);
}

void FileWatcher::setDelay(int ms)
{
    m_timer->setInterval(ms);
}

void FileWatcher::ensureWatcher()
{
    if (m_watcher)
        return;
    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, &FileWatcher::schedule);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &FileWatcher::scheduleDir);
}

QString FileWatcher::dirOf(const QString &path)
{
    return QFileInfo(path).absolutePath();
}

QByteArray FileWatcher::fingerprint(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha1);
}

bool FileWatcher::readFingerprint(const QString &path, QByteArray *out)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!hash.addData(&file))
        return false;
    *out = hash.result();
    return true;
}

void FileWatcher::watch(const QString &path)
{
    if (path.isEmpty())
        return;
    ensureWatcher();
    const bool isNew = !m_entries.contains(path);
    Entry &entry = m_entries[path];
    entry.exists = QFileInfo::exists(path);
    entry.fingerprint.clear();
    if (entry.exists)
        readFingerprint(path, &entry.fingerprint);
    m_pending.remove(path);   // la référence est à jour : rien à vérifier

    if (isNew) {
        const QString dir = dirOf(path);
        if (m_dirs[dir]++ == 0 && QFileInfo::exists(dir))
            m_watcher->addPath(dir);
    }
    rearm(path);
}

void FileWatcher::unwatch(const QString &path)
{
    if (!m_entries.remove(path))
        return;
    m_pending.remove(path);
    if (m_watcher->files().contains(path))
        m_watcher->removePath(path);
    const QString dir = dirOf(path);
    if (--m_dirs[dir] <= 0) {
        m_dirs.remove(dir);
        if (m_watcher->directories().contains(dir))
            m_watcher->removePath(dir);
    }
}

void FileWatcher::rearm(const QString &path)
{
    if (m_watcher && QFileInfo::exists(path) && !m_watcher->files().contains(path))
        m_watcher->addPath(path);
}

void FileWatcher::schedule(const QString &path)
{
    if (!m_entries.contains(path))
        return;
    m_pending.insert(path);
    m_timer->start();
}

void FileWatcher::scheduleDir(const QString &dir)
{
    // Un événement de dossier ne dit pas quel fichier : tous ceux qu'on suit dedans.
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
        if (dirOf(it.key()) == dir)
            m_pending.insert(it.key());
    }
    if (!m_pending.isEmpty())
        m_timer->start();
}

void FileWatcher::checkPending()
{
    const QSet<QString> pending = std::exchange(m_pending, {});
    for (const QString &path : pending)
        check(path);
}

void FileWatcher::check(const QString &path)
{
    auto it = m_entries.find(path);
    if (it == m_entries.end())
        return;
    rearm(path);
    const bool exists = QFileInfo::exists(path);
    if (!exists) {
        if (it->exists) {
            it->exists = false;
            Q_EMIT fileRemoved(path);
        }
        return;
    }
    QByteArray current;
    if (!readFingerprint(path, &current))
        return;   // illisible pour l'instant (droits, écriture en cours) : on attend
    const bool wasMissing = !it->exists;
    it->exists = true;
    if (current == it->fingerprint) {
        if (wasMissing)
            Q_EMIT fileRestored(path);
        return;
    }
    it->fingerprint = current;
    Q_EMIT fileChanged(path);
}
