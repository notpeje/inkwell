#include "project/ProjectIndex.h"

#include "project/FileSearch.h"

#include <QDir>
#include <QThread>

ProjectIndex::ProjectIndex(QObject *parent)
    : QObject(parent)
{
}

ProjectIndex::~ProjectIndex()
{
    cancel();
}

void ProjectIndex::setRoot(const QString &dir)
{
    const QString root = dir.isEmpty() ? QString() : QDir(dir).absolutePath();
    if (root == m_root)
        return;
    cancel();
    m_root = root;
    m_files.clear();
    m_ready = false;
    m_truncated = false;
}

ProjectIndex::Scan ProjectIndex::scan(const QString &root, const std::atomic<bool> *cancel)
{
    Scan result;
    // Un fichier de plus que la limite : pour savoir si la liste est tronquée.
    const QStringList paths = FileSearch::collectFiles(root, cancel, FileLimit + 1);
    result.truncated = paths.size() > FileLimit;
    const QDir dir(root);
    result.files.reserve(std::min<qsizetype>(paths.size(), FileLimit));
    for (const QString &path : paths) {
        if (result.files.size() == FileLimit)
            break;
        result.files << dir.relativeFilePath(path);
    }
    return result;
}

void ProjectIndex::refresh()
{
    if (m_root.isEmpty() || isRunning())
        return;
    if (m_thread)
        m_thread->wait();   // fil fini, pas encore détruit
    m_cancel = false;
    const int generation = ++m_generation;
    const QString root = m_root;
    m_thread.reset(QThread::create([this, root, generation] {
        Scan result = scan(root, &m_cancel);
        if (m_cancel.load())
            return;
        // Résultat rendu au fil principal ; ignoré si la racine a changé entre-temps.
        QMetaObject::invokeMethod(
            this, [this, generation, result = std::move(result)] {
                if (generation != m_generation)
                    return;
                m_files = result.files;
                m_truncated = result.truncated;
                m_ready = true;
                Q_EMIT updated();
            },
            Qt::QueuedConnection);
    }));
    m_thread->start(QThread::LowPriority);
}

void ProjectIndex::cancel()
{
    if (!m_thread)
        return;
    m_cancel = true;
    m_thread->wait();
    m_thread.reset();
    ++m_generation;
}

bool ProjectIndex::isRunning() const
{
    return m_thread && m_thread->isRunning();
}

QString ProjectIndex::absolutePath(const QString &relative) const
{
    return QDir(m_root).filePath(relative);
}
