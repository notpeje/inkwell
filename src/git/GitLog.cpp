#include "git/GitLog.h"

#include "git/GitRepository.h"
#include "git/GitSafety.h"

#include <QProcess>

GitLog::GitLog(QObject *parent)
    : QObject(parent)
{
}

GitLog::~GitLog()
{
    // Le processus enfant est tué à sa destruction : plus de signal vers cet objet.
    if (m_process)
        m_process->disconnect(this);
}

QStringList GitLog::arguments(int maxCount)
{
    return {QStringLiteral("--no-optional-locks"), QStringLiteral("log"), QStringLiteral("--all"),
            QStringLiteral("--topo-order"), QStringLiteral("--decorate=full"),
            QStringLiteral("--max-count=%1").arg(maxCount), QStringLiteral("-z"),
            QStringLiteral("--format=%H%x1f%P%x1f%an%x1f%at%x1f%D%x1f%s")};
}

QList<GitLog::Commit> GitLog::parse(const QByteArray &output)
{
    QList<Commit> commits;
    for (const QByteArray &record : output.split('\0')) {
        const QList<QByteArray> f = record.split('\x1f');
        if (f.size() < 6 || f.at(0).trimmed().isEmpty())
            continue;
        Commit c;
        c.oid = QString::fromLatin1(f.at(0).trimmed());   // un saut de ligne peut précéder
        const QString parents = QString::fromLatin1(f.at(1));
        c.parents = parents.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        c.author = QString::fromUtf8(f.at(2));
        c.time = f.at(3).toLongLong();
        const QString refs = QString::fromUtf8(f.at(4));
        c.refs = refs.split(QStringLiteral(", "), Qt::SkipEmptyParts);
        // Le sujet est le dernier champ : un U+001F dans le message y reste.
        QByteArray subject = f.at(5);
        for (qsizetype i = 6; i < f.size(); ++i)
            subject += '\x1f' + f.at(i);
        c.subject = QString::fromUtf8(subject);
        commits << c;
    }
    return commits;
}

void GitLog::setDir(const QString &dir)
{
    if (dir == m_dir)
        return;
    stop();
    m_dir = dir;
    m_error.clear();
    if (!m_commits.isEmpty()) {
        m_commits.clear();
        Q_EMIT loaded(true);
    }
}

void GitLog::stop()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->deleteLater();
        m_process = nullptr;
    }
    m_pending = false;
    m_changed = false;
}

void GitLog::reload()
{
    if (m_dir.isEmpty())
        return;
    if (m_process) {
        m_pending = true;   // relancée à la fin de la lecture en cours
        return;
    }
    m_pending = false;
    const QString program = GitRepository::gitProgram();
    if (program.isEmpty()) {
        m_error = tr("git introuvable");
        Q_EMIT loaded(false);
        return;
    }
    auto *process = new QProcess(this);
    m_process = process;
    auto finish = [this, process] {
        if (m_process != process)
            return;   // déjà traité (erreur puis fin) ou abandonné
        m_process = nullptr;
        onFinished(process);
        process->deleteLater();   // pas pendant son propre signal
    };
    connect(process, &QProcess::finished, this, finish);
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish();
    });
    process->setWorkingDirectory(m_dir);
    process->start(program, GitSafety::options(m_dir) + arguments());
}

void GitLog::onFinished(QProcess *process)
{
    bool &changed = m_changed;   // cumulé jusqu'au prochain loaded()
    if (process->error() == QProcess::FailedToStart || process->exitStatus() != QProcess::NormalExit) {
        m_error = tr("git n'a pas pu être lancé");
    } else if (process->exitCode() != 0) {
        // Dépôt sans commit : git log échoue, l'historique est simplement vide.
        m_error = QString::fromUtf8(process->readAllStandardError()).trimmed();
        changed = changed || !m_commits.isEmpty();
        m_commits.clear();
    } else {
        m_error.clear();
        QList<Commit> commits = parse(process->readAllStandardOutput());
        if (commits != m_commits) {
            m_commits = std::move(commits);
            changed = true;
        }
    }
    if (m_pending) {
        reload();   // le résultat lu est déjà dépassé
        return;
    }
    const bool result = m_changed;
    m_changed = false;
    Q_EMIT loaded(result);
}
