#include "git/GitBranches.h"

#include "git/GitRepository.h"
#include "git/GitSafety.h"

#include <QProcess>

#include <algorithm>

namespace {

// Options communes : noms accentués lisibles.
QStringList common()
{
    return {QStringLiteral("-c"), QStringLiteral("core.quotepath=false")};
}

const QByteArray HeadsPrefix = "refs/heads/";
const QByteArray RemotesPrefix = "refs/remotes/";

} // namespace

GitBranches::GitBranches(QObject *parent)
    : QObject(parent)
{
}

GitBranches::~GitBranches()
{
    // Le processus enfant est tué à sa destruction : plus de signal vers cet objet.
    if (m_process)
        m_process->disconnect(this);
}

QStringList GitBranches::listArguments()
{
    return common()
           + QStringList{QStringLiteral("--no-optional-locks"), QStringLiteral("for-each-ref"),
                         QStringLiteral("--format=%(HEAD)%00%(refname)%00%(upstream:short)"),
                         QStringLiteral("refs/heads"), QStringLiteral("refs/remotes")};
}

QList<GitBranches::Branch> GitBranches::parse(const QByteArray &output)
{
    QList<Branch> locals;
    QList<Branch> remotes;
    for (const QByteArray &line : output.split('\n')) {
        const QList<QByteArray> fields = line.split('\0');
        if (fields.size() < 3)
            continue;
        const QByteArray &ref = fields.at(1);
        Branch branch;
        if (ref.startsWith(HeadsPrefix)) {
            branch.name = QString::fromUtf8(ref.mid(HeadsPrefix.size()));
            branch.current = fields.at(0) == "*";
            branch.upstream = QString::fromUtf8(fields.at(2));
            locals << branch;
        } else if (ref.startsWith(RemotesPrefix) && !ref.endsWith("/HEAD")) {
            branch.name = QString::fromUtf8(ref.mid(RemotesPrefix.size()));
            branch.remote = true;
            remotes << branch;
        }
    }
    // Une distante déjà suivie se rejoint par sa branche locale.
    for (const Branch &remote : std::as_const(remotes)) {
        const bool tracked = std::any_of(locals.cbegin(), locals.cend(), [&remote](const Branch &b) {
            return !b.remote && b.upstream == remote.name;
        });
        if (!tracked)
            locals << remote;
    }
    return locals;
}

QStringList GitBranches::switchArguments(const Branch &branch)
{
    // -q : sans lui, switch relance status dans un sous-module modifié pour le signaler.
    QStringList args = common() << QStringLiteral("switch") << QStringLiteral("-q");
    if (branch.remote)
        args << QStringLiteral("--track");
    // Un nom venu du dépôt (« --detach », « -f »…) n'est jamais lu comme une option.
    return args << QStringLiteral("--end-of-options") << branch.name;
}

QStringList GitBranches::createArguments(const QString &name)
{
    return common() << QStringLiteral("switch") << QStringLiteral("-q") << QStringLiteral("-c") << name;
}

QString GitBranches::errorMessage(const QByteArray &stderrOutput)
{
    QString line = QString::fromUtf8(stderrOutput).trimmed().section(QLatin1Char('\n'), 0, 0).trimmed();
    for (const QLatin1String prefix : {QLatin1String("error: "), QLatin1String("fatal: ")}) {
        if (line.startsWith(prefix))
            line = line.mid(prefix.size());
    }
    return line.isEmpty() ? tr("Échec de git") : line;
}

void GitBranches::setDir(const QString &dir)
{
    if (dir == m_dir)
        return;
    stop();
    m_dir = dir;
}

void GitBranches::list()
{
    start(Kind::List, listArguments());
}

void GitBranches::switchTo(const Branch &branch)
{
    start(Kind::Switch, switchArguments(branch));
}

void GitBranches::create(const QString &name)
{
    start(Kind::Switch, createArguments(name));
}

void GitBranches::stop()
{
    if (!m_process)
        return;
    m_process->disconnect(this);
    m_process->kill();
    m_process->deleteLater();
    m_process = nullptr;
}

void GitBranches::start(Kind kind, const QStringList &args)
{
    stop();
    m_kind = kind;
    if (m_dir.isEmpty() || GitRepository::gitProgram().isEmpty()) {
        fail(tr("Git est introuvable"));
        return;
    }
    auto *process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::finished, this, &GitBranches::onFinished);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && process == m_process) {
            stop();
            fail(tr("Git ne démarre pas"));
        }
    });
    GitSafety::start(process, m_dir, args);
}

void GitBranches::onFinished()
{
    if (!m_process)
        return;
    const bool ok = m_process->exitStatus() == QProcess::NormalExit && m_process->exitCode() == 0;
    const QByteArray output = m_process->readAllStandardOutput();
    const QByteArray error = m_process->readAllStandardError();
    m_process->disconnect(this);
    m_process->deleteLater();   // pas pendant son propre signal
    m_process = nullptr;
    if (!ok) {
        fail(errorMessage(error));
        return;
    }
    if (m_kind == Kind::List)
        Q_EMIT listed(parse(output));
    else
        Q_EMIT switched(true, QString());
}

void GitBranches::fail(const QString &error)
{
    if (m_kind == Kind::List)
        Q_EMIT listed({});
    else
        Q_EMIT switched(false, error);
}
