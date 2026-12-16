#include "git/GitChanges.h"

#include "editor/TextEncoding.h"
#include "git/GitBranches.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <utility>

namespace {

// Chemins par commande : la ligne de commande a une taille limitée.
constexpr qsizetype BatchSize = 200;

} // namespace

GitChanges::GitChanges(QObject *parent)
    : QObject(parent)
{
    connect(&m_command, &GitCommand::finished, this, &GitChanges::onFinished);
    connect(&m_diff, &GitCommand::finished, this, [this](const GitCommand::Result &result) {
        QString text = result.ok() ? TextEncoding::decode(result.output).text : GitBranches::errorMessage(result.errors);
        if (result.truncated)
            text += tr("\n… coupé : plus de %1 Mo\n").arg(MaxBytes / (1024 * 1024));
        Q_EMIT diffReady(m_diffPath, text.isEmpty() ? tr("Aucune différence avec le dernier commit") : text);
    });
}

QList<GitChanges::File> GitChanges::filesFrom(const GitRepository::Status &status)
{
    QList<File> files;
    for (auto it = status.files.cbegin(); it != status.files.cend(); ++it) {
        const GitRepository::FileStatus s = it.value();
        if (s.index == '!')
            continue;
        File file{it.key(), s, Staged::No};
        if (s.index != '.' && s.index != '?' && s.index != 'U' && s.worktree != 'U')
            file.staged = s.worktree == '.' ? Staged::Yes : Staged::Partly;
        files << file;
    }
    std::sort(files.begin(), files.end(), [](const File &a, const File &b) { return a.path < b.path; });
    return files;
}

QStringList GitChanges::diffArguments(const QString &path)
{
    return {QStringLiteral("-c"), QStringLiteral("core.quotepath=false"), QStringLiteral("--no-optional-locks"),
            QStringLiteral("--literal-pathspecs"), QStringLiteral("diff"), QStringLiteral("--no-color"),
            QStringLiteral("--no-ext-diff"), QStringLiteral("--no-textconv"), QStringLiteral("--no-renames"),
            QStringLiteral("--ignore-submodules=dirty"), QStringLiteral("--submodule=short"),
            QStringLiteral("HEAD"), QStringLiteral("--"), path};
}

QStringList GitChanges::commitArguments(const QString &message)
{
    // Réglages du dépôt qui feraient descendre git dans les sous-modules, ou lancer un
    // ménage en arrière-plan : coupés. --cleanup : une ligne « # … » reste dans le message.
    return {QStringLiteral("-c"), QStringLiteral("diff.ignoreSubmodules=dirty"),
            QStringLiteral("-c"), QStringLiteral("status.submoduleSummary=false"),
            QStringLiteral("-c"), QStringLiteral("gc.auto=0"),
            QStringLiteral("-c"), QStringLiteral("maintenance.auto=false"),
            QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--no-edit"),
            QStringLiteral("--cleanup=whitespace"), QStringLiteral("--message=") + message};
}

QString GitChanges::newFileText(const QString &absolutePath)
{
    const QFileInfo info(absolutePath);
    if (info.isSymLink())
        return tr("Nouveau lien vers %1\n").arg(info.symLinkTarget());
    if (!info.isFile())
        return info.isDir() ? tr("Dépôt Git imbriqué, non suivi\n") : tr("Ce n'est pas un fichier ordinaire\n");
    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly))
        return file.errorString();
    const QByteArray data = file.read(MaxBytes + 1);
    const TextEncoding::Decoded decoded = TextEncoding::decode(data.left(MaxBytes));
    if (decoded.invalid)
        return tr("Nouveau fichier binaire\n");
    QStringList lines = decoded.text.split(QLatin1Char('\n'));
    if (lines.constLast().isEmpty())
        lines.removeLast();
    QString text = tr("Nouveau fichier\n") + QStringLiteral("@@ -0,0 +1,%1 @@\n").arg(lines.size());
    for (const QString &line : std::as_const(lines))
        text += QLatin1Char('+') + line + QLatin1Char('\n');
    if (data.size() > MaxBytes)
        text += tr("\n… coupé : plus de %1 Mo\n").arg(MaxBytes / (1024 * 1024));
    return text;
}

void GitChanges::setDir(const QString &dir)
{
    if (dir == m_dir)
        return;
    m_command.stop();
    m_diff.stop();
    m_writes.clear();
    m_message.clear();
    m_step = Step::None;
    m_reload = false;
    m_dir = dir;
    m_files.clear();
    Q_EMIT filesChanged();
}

bool GitChanges::hasStaged() const
{
    return std::any_of(m_files.cbegin(), m_files.cend(), [](const File &f) { return f.staged != Staged::No; });
}

void GitChanges::reload()
{
    m_reload = true;
    next();
}

void GitChanges::setStaged(const QStringList &paths, bool staged)
{
    for (qsizetype i = 0; i < paths.size(); i += BatchSize) {
        const QStringList some = paths.mid(i, BatchSize);
        m_writes << (staged ? QStringList{QStringLiteral("update-index"), QStringLiteral("--add"), QStringLiteral("--remove"),
                                          QStringLiteral("--replace"), QStringLiteral("--")}
                            : QStringList{QStringLiteral("--literal-pathspecs"), QStringLiteral("reset"), QStringLiteral("-q"),
                                          QStringLiteral("--")})
                        + some;
    }
    reload();
}

void GitChanges::commit(const QString &message)
{
    m_message = message;
    reload();
}

void GitChanges::next()
{
    if (m_dir.isEmpty() || (m_command.isRunning() && m_step != Step::Status))
        return;   // une écriture n'est jamais interrompue : la suite après elle
    if (!m_writes.isEmpty()) {
        m_step = Step::Write;
        m_command.start(m_dir, m_writes.takeFirst());
    } else if (!m_message.isEmpty()) {
        m_step = Step::Commit;
        m_command.start(m_dir, commitArguments(std::exchange(m_message, QString())));
    } else if (m_reload) {
        m_reload = false;
        m_step = Step::Status;
        m_command.start(m_dir, {QStringLiteral("--no-optional-locks"), QStringLiteral("status"), QStringLiteral("--porcelain=v2"),
                                QStringLiteral("--branch"), QStringLiteral("--no-renames"), QStringLiteral("--untracked-files=all"),
                                QStringLiteral("--ignore-submodules=dirty"), QStringLiteral("-z")});
    }
}

void GitChanges::onFinished(const GitCommand::Result &result)
{
    const Step step = std::exchange(m_step, Step::None);
    if (step == Step::Status) {
        if (result.ok()) {
            const GitRepository::Status status = GitRepository::parse(result.output);
            m_hasHead = !status.oid.isEmpty();
            const QList<File> files = filesFrom(status);
            if (files != m_files) {
                m_files = files;
                Q_EMIT filesChanged();
            }
        }
    } else if (!result.ok()) {
        m_writes.clear();
        m_message.clear();   // pas de commit si l'indexation demandée a échoué
        Q_EMIT failed(result.started ? GitBranches::errorMessage(result.errors) : tr("Git ne démarre pas"));
    } else if (step == Step::Commit) {
        Q_EMIT committed();
    }
    next();
}

void GitChanges::requestDiff(const File &file)
{
    m_diff.stop();
    m_diffPath = file.path;
    // Sans commit, tout est nouveau.
    if (file.isUntracked() || !m_hasHead) {
        Q_EMIT diffReady(file.path, newFileText(QDir(m_dir).filePath(file.path)));
        return;
    }
    m_diff.start(m_dir, diffArguments(file.path), MaxBytes);
}
