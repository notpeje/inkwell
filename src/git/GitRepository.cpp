#include "git/GitRepository.h"

#include "git/GitSafety.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>

GitRepository::GitRepository(QObject *parent)
    : QObject(parent)
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(300);
    connect(&m_refreshTimer, &QTimer::timeout, this, &GitRepository::startStatus);
    // HEAD et l'index sont remplacés par renommage : surveillés à nouveau à chaque fois.
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        watchGitDir();
        refresh();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        watchGitDir();
        refresh();
    });
}

GitRepository::~GitRepository()
{
    // Le processus enfant est tué à sa destruction : plus de signal vers cet objet.
    if (m_process)
        m_process->disconnect(this);
}

QString GitRepository::gitProgram()
{
    return QStandardPaths::findExecutable(QStringLiteral("git"));
}

GitRepository::Status GitRepository::parse(const QByteArray &output)
{
    Status status;
    const QList<QByteArray> records = output.split('\0');
    // Champs séparés par des espaces avant le chemin (qui peut en contenir).
    auto pathAfter = [](const QByteArray &record, int fields) {
        int at = 0;
        for (int i = 0; i < fields && at >= 0; ++i)
            at = record.indexOf(' ', at) + 1;
        return at > 0 ? QString::fromUtf8(record.mid(at)) : QString();
    };
    for (qsizetype i = 0; i < records.size(); ++i) {
        const QByteArray &r = records.at(i);
        if (r.isEmpty())
            continue;
        if (r.startsWith("# ")) {
            const QByteArray value = r.mid(r.indexOf(' ', 2) + 1);
            if (r.startsWith("# branch.oid "))
                status.oid = value == "(initial)" ? QString() : QString::fromUtf8(value);
            else if (r.startsWith("# branch.head "))
                status.branch = value == "(detached)" ? QString() : QString::fromUtf8(value);
            else if (r.startsWith("# branch.upstream "))
                status.upstream = QString::fromUtf8(value);
            else if (r.startsWith("# branch.ab ")) {
                const QList<QByteArray> ab = value.split(' ');
                if (ab.size() == 2) {
                    status.ahead = ab.at(0).mid(1).toInt();
                    status.behind = ab.at(1).mid(1).toInt();
                }
            }
            continue;
        }
        const char kind = r.at(0);
        if ((kind == '?' || kind == '!') && r.size() > 2) {
            status.files.insert(QString::fromUtf8(r.mid(2)), {kind, kind});
        } else if ((kind == '1' || kind == '2' || kind == 'u') && r.size() > 4) {
            // 1 : 8 champs avant le chemin ; 2 (renommé, copié) : 9, puis l'ancien chemin
            // dans l'enregistrement suivant ; u (conflit) : 10.
            const int fields = kind == '1' ? 8 : kind == '2' ? 9 : 10;
            const QString path = pathAfter(r, fields);
            if (!path.isEmpty())
                status.files.insert(path, {r.at(2), r.at(3)});
            if (kind == '2')
                ++i;   // ancien chemin
        }
    }
    return status;
}

QString GitRepository::headName() const
{
    if (!m_status.branch.isEmpty())
        return m_status.branch;
    return m_status.oid.left(7);
}

void GitRepository::setRoot(const QString &dir)
{
    const QString root = QDir(dir).absolutePath();
    if (root == m_root)
        return;
    m_root = root;
    const bool wasRepository = isRepository();
    reset();
    if (wasRepository)
        Q_EMIT changed();
    startLocate();
}

void GitRepository::refresh()
{
    if (isRepository())
        m_refreshTimer.start();
}

void GitRepository::reset()
{
    m_refreshTimer.stop();
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->deleteLater();
        m_process = nullptr;
    }
    m_pending = false;
    m_topLevel.clear();
    m_gitDir.clear();
    m_status = {};
    m_statusRead = false;
    if (!m_watcher.files().isEmpty())
        m_watcher.removePaths(m_watcher.files());
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
}

void GitRepository::run(const QString &dir, const QStringList &args,
                        void (GitRepository::*done)(QProcess *))
{
    auto *process = new QProcess(this);
    m_process = process;
    auto finish = [this, process, done] {
        if (m_process != process)
            return;   // déjà traité (erreur puis fin) ou abandonné
        m_process = nullptr;
        (this->*done)(process);
        process->deleteLater();   // pas pendant son propre signal
    };
    connect(process, &QProcess::finished, this, finish);
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish();
    });
    GitSafety::start(process, dir, args);
}

void GitRepository::startLocate()
{
    if (gitProgram().isEmpty() || m_root.isEmpty() || !QDir(m_root).exists())
        return;
    run(m_root, {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel"), QStringLiteral("--absolute-git-dir")},
        &GitRepository::onLocateFinished);
}

void GitRepository::onLocateFinished(QProcess *process)
{
    if (process->error() == QProcess::FailedToStart || process->exitStatus() != QProcess::NormalExit
        || process->exitCode() != 0)
        return;   // hors dépôt, ou git inutilisable
    const QList<QByteArray> lines = process->readAllStandardOutput().trimmed().split('\n');
    if (lines.size() < 2)
        return;
    m_topLevel = QDir(QString::fromUtf8(lines.at(0).trimmed())).absolutePath();
    m_gitDir = QDir(QString::fromUtf8(lines.at(1).trimmed())).absolutePath();
    watchGitDir();
    startStatus();
}

void GitRepository::startStatus()
{
    if (!isRepository())
        return;
    if (m_process) {
        m_pending = true;   // relancée à la fin de la commande en cours
        return;
    }
    m_pending = false;
    run(m_topLevel,
        // --ignore-submodules=dirty : git n'entre pas dans un sous-module (sa config, ses
        // filtres) ; un sous-module sur un autre commit reste signalé.
        {QStringLiteral("--no-optional-locks"), QStringLiteral("status"), QStringLiteral("--porcelain=v2"),
         QStringLiteral("--branch"), QStringLiteral("--ignored=matching"),
         QStringLiteral("--ignore-submodules=dirty"), QStringLiteral("-z")},
        &GitRepository::onStatusFinished);
}

void GitRepository::onStatusFinished(QProcess *process)
{
    if (process->error() != QProcess::FailedToStart && process->exitStatus() == QProcess::NormalExit
        && process->exitCode() == 0) {
        Status status = parse(process->readAllStandardOutput());
        // Le premier état est toujours signalé (dépôt trouvé).
        if (status != m_status || !m_statusRead) {
            m_status = std::move(status);
            m_statusRead = true;
            Q_EMIT changed();
        }
    }
    if (m_pending)
        startStatus();
}

void GitRepository::watchGitDir()
{
    if (m_gitDir.isEmpty())
        return;
    QStringList paths = {m_gitDir};
    for (const char *name : {"HEAD", "index"}) {
        const QString path = m_gitDir + QLatin1Char('/') + QLatin1String(name);
        if (QFile::exists(path))
            paths << path;
    }
    const QStringList watched = m_watcher.files() + m_watcher.directories();
    for (const QString &path : paths) {
        if (!watched.contains(path))
            m_watcher.addPath(path);
    }
}
