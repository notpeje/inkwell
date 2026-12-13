#include "git/GitShow.h"

#include "git/GitRepository.h"
#include "git/GitSafety.h"

#include <QProcess>

namespace {

// Options communes : sans verrou, chemins accentués lisibles.
QStringList common()
{
    return {QStringLiteral("-c"), QStringLiteral("core.quotepath=false"), QStringLiteral("--no-optional-locks")};
}

} // namespace

GitShow::GitShow(QObject *parent)
    : QObject(parent)
{
}

GitShow::~GitShow()
{
    // Le processus enfant est tué à sa destruction : plus de signal vers cet objet.
    if (m_process)
        m_process->disconnect(this);
}

QStringList GitShow::commitArguments(const QString &oid)
{
    return common()
           + QStringList{QStringLiteral("show"), QStringLiteral("--no-color"), QStringLiteral("--no-ext-diff"),
                         QStringLiteral("--no-textconv"), QStringLiteral("--stat"), QStringLiteral("--patch"),
                         QStringLiteral("--diff-merges=first-parent"),
                         QStringLiteral("--date=format-local:%Y-%m-%d %H:%M"),
                         QStringLiteral("--end-of-options"), oid, QStringLiteral("--")};
}

QStringList GitShow::workingArguments(bool hasHead)
{
    return common()
           + QStringList{QStringLiteral("diff"), QStringLiteral("--no-color"), QStringLiteral("--no-ext-diff"),
                         QStringLiteral("--no-textconv"), QStringLiteral("--stat"), QStringLiteral("--patch"),
                         hasHead ? QStringLiteral("HEAD") : QStringLiteral("--cached"), QStringLiteral("--")};
}

QString GitShow::untrackedText(const QByteArray &output)
{
    QString text;
    for (const QByteArray &name : output.split('\0')) {
        if (!name.isEmpty())
            text += QStringLiteral("    ") + QString::fromUtf8(name) + QLatin1Char('\n');
    }
    return text.isEmpty() ? text : tr("Fichiers non suivis :\n") + text;
}

void GitShow::setDir(const QString &dir)
{
    if (dir == m_dir)
        return;
    stop();
    m_dir = dir;
}

void GitShow::showCommit(const QString &oid)
{
    m_diff.clear();
    start(Step::Commit, commitArguments(oid));
}

void GitShow::showWorkingChanges(bool hasHead)
{
    m_diff.clear();
    start(Step::WorkingDiff, workingArguments(hasHead));
}

void GitShow::stop()
{
    if (!m_process)
        return;
    m_process->disconnect(this);
    m_process->kill();
    m_process->deleteLater();
    m_process = nullptr;
}

void GitShow::start(Step step, const QStringList &args)
{
    stop();
    m_step = step;
    m_output.clear();
    m_truncated = false;
    if (m_dir.isEmpty() || GitRepository::gitProgram().isEmpty()) {
        finish(tr("Git est introuvable"));
        return;
    }
    auto *process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::readyReadStandardOutput, this, &GitShow::onReadyRead);
    connect(process, &QProcess::finished, this, &GitShow::onFinished);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && process == m_process) {
            stop();
            finish(tr("Git ne démarre pas"));
        }
    });
    process->setWorkingDirectory(m_dir);
    process->start(GitRepository::gitProgram(), GitSafety::options(m_dir) + args);
}

void GitShow::onReadyRead()
{
    if (!m_process)
        return;
    m_output += m_process->readAllStandardOutput();
    if (m_output.size() <= MaxBytes)
        return;
    // Trop long : coupé à la dernière ligne entière, la suite n'est pas lue.
    m_output.truncate(MaxBytes);
    m_output.truncate(m_output.lastIndexOf('\n') + 1);
    m_truncated = true;
    stop();
    onFinished();
}

void GitShow::onFinished()
{
    if (m_process) {
        m_output += m_process->readAllStandardOutput();
        const bool failed = m_process->exitStatus() != QProcess::NormalExit || m_process->exitCode() != 0;
        const QString error = QString::fromUtf8(m_process->readAllStandardError()).trimmed();
        m_process->disconnect(this);
        m_process->deleteLater();   // pas pendant son propre signal
        m_process = nullptr;
        if (failed) {
            finish(error.isEmpty() ? tr("Échec de git") : error);
            return;
        }
    }
    QString text = QString::fromUtf8(m_output);
    if (m_truncated)
        text += tr("\n… coupé : plus de %1 Mo\n").arg(MaxBytes / (1024 * 1024));
    switch (m_step) {
    case Step::Commit:
        finish(text);
        return;
    case Step::WorkingDiff:
        m_diff = text.toUtf8();
        start(Step::Untracked, common() + QStringList{QStringLiteral("ls-files"), QStringLiteral("--others"),
                                                      QStringLiteral("--exclude-standard"), QStringLiteral("-z")});
        return;
    case Step::Untracked: {
        const QString diff = QString::fromUtf8(m_diff);
        const QString untracked = untrackedText(m_truncated ? QByteArray() : m_output);
        QString all = diff;
        if (!untracked.isEmpty())
            all += (diff.isEmpty() ? QString() : QStringLiteral("\n")) + untracked;
        finish(all.isEmpty() ? tr("Aucune modification en cours") : all);
        return;
    }
    }
}

void GitShow::finish(const QString &text)
{
    m_text = text;
    Q_EMIT shown(m_text);
}
