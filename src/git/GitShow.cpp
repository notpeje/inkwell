#include "git/GitShow.h"

#include "git/GitRepository.h"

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
    connect(&m_command, &GitCommand::finished, this, &GitShow::onFinished);
}

QStringList GitShow::commitArguments(const QString &oid)
{
    return common()
           + QStringList{QStringLiteral("show"), QStringLiteral("--no-color"), QStringLiteral("--no-ext-diff"),
                         QStringLiteral("--no-textconv"), QStringLiteral("--submodule=short"), QStringLiteral("--stat"), QStringLiteral("--patch"),
                         QStringLiteral("--diff-merges=first-parent"), QStringLiteral("--format=%b"),
                         QStringLiteral("--end-of-options"), oid, QStringLiteral("--")};
}

QStringList GitShow::workingArguments(bool hasHead)
{
    return common()
           + QStringList{QStringLiteral("diff"), QStringLiteral("--no-color"), QStringLiteral("--no-ext-diff"),
                         QStringLiteral("--no-textconv"), QStringLiteral("--submodule=short"), QStringLiteral("--ignore-submodules=dirty"),
                         QStringLiteral("--stat"), QStringLiteral("--patch"), hasHead ? QStringLiteral("HEAD") : QStringLiteral("--cached"), QStringLiteral("--")};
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
    m_command.stop();
}

void GitShow::start(Step step, const QStringList &args)
{
    stop();
    m_step = step;
    if (m_dir.isEmpty() || GitRepository::gitProgram().isEmpty()) {
        finish(tr("Git est introuvable"));
        return;
    }
    m_command.start(m_dir, args, MaxBytes);
}

void GitShow::onFinished(const GitCommand::Result &result)
{
    if (!result.started) {
        finish(tr("Git ne démarre pas"));
        return;
    }
    if (!result.ok()) {
        const QString error = QString::fromUtf8(result.errors).trimmed();
        finish(error.isEmpty() ? tr("Échec de git") : error);
        return;
    }
    QString text = QString::fromUtf8(result.output);
    if (result.truncated)
        text += tr("\n… coupé : plus de %1 Mo\n").arg(MaxBytes / (1024 * 1024));
    switch (m_step) {
    case Step::Commit:
        // Message d'une seule ligne : ni ligne vide ni séparateur en tête.
        while (text.startsWith(QLatin1Char('\n')))
            text.remove(0, 1);
        if (text.startsWith(QLatin1String("---\n")))   // sépare le message des fichiers
            text.remove(0, 4);
        finish(text);
        return;
    case Step::WorkingDiff:
        m_diff = text.toUtf8();
        start(Step::Untracked, common() + QStringList{QStringLiteral("ls-files"), QStringLiteral("--others"),
                                                      QStringLiteral("--exclude-standard"), QStringLiteral("-z")});
        return;
    case Step::Untracked: {
        const QString diff = QString::fromUtf8(m_diff);
        const QString untracked = untrackedText(result.truncated ? QByteArray() : result.output);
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
