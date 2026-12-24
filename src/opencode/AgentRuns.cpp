#include "opencode/AgentRuns.h"

#include "terminal/TerminalPanel.h"
#include "ui/RoundedPanel.h"

#include <QDir>
#include <QFileInfo>
#include <QStackedWidget>
#include <QStandardPaths>

#include <algorithm>

namespace {

QString realDir(const QString &dir)
{
    const QString path = AgentRuns::expanded(dir);
    const QString real = QFileInfo(path).canonicalFilePath();
    return real.isEmpty() ? QDir::cleanPath(path) : real;   // disparu : le terminal reste lisible
}

} // namespace

AgentRuns::AgentRuns(QStackedWidget *terminals, QObject *parent)
    : QObject(parent)
    , m_terminals(terminals)
{
}

QString AgentRuns::findProgram(const QString &setting)
{
    if (!setting.isEmpty())
        return QStandardPaths::findExecutable(expanded(setting));
    // Lancé depuis le menu du bureau, Inkwell n'a pas toujours le PATH du shell.
    const QString found = QStandardPaths::findExecutable(QStringLiteral("opencode"));
    return found.isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("opencode"), {QDir::homePath() + QStringLiteral("/.opencode/bin")})
                           : found;
}

QString AgentRuns::expanded(const QString &dir)
{
    if (dir == QLatin1String("~") || dir.startsWith(QLatin1String("~/")))
        return QDir::homePath() + dir.sliced(1);
    return dir;
}

QString AgentRuns::shortened(const QString &dir)
{
    const QString home = QDir::homePath();
    return dir == home || dir.startsWith(home + QLatin1Char('/')) ? QLatin1Char('~') + dir.sliced(home.size()) : dir;
}

QString AgentRuns::folderError(const QString &dir)
{
    const QString path = expanded(dir);
    if (!QDir::isAbsolutePath(path))
        return tr("%1 : chemin complet attendu").arg(dir);
    if (!QFileInfo(path).isDir())
        return tr("%1 : dossier introuvable").arg(dir);
    const QDir real(realDir(path));
    if (real.isRoot() || real == QDir(realDir(QDir::homePath())))
        return tr("%1 : trop large pour un agent, choisis un dossier de travail").arg(dir);
    return {};
}

bool AgentRuns::isInGit(const QString &dir)
{
    QDir parent(realDir(dir));
    do {
        if (QFileInfo::exists(parent.filePath(QStringLiteral(".git"))))
            return true;
    } while (parent.cdUp());
    return false;
}

QStringList AgentRuns::arguments(const QString &agent, const QString &task)
{
    return {QStringLiteral("run"), QStringLiteral("--standalone"), QStringLiteral("--agent=") + agent, QStringLiteral("--"), task};
}

Theme AgentRuns::terminalTheme(const Theme &theme)
{
    Theme own = theme;
    own.name += QStringLiteral("-terminal");   // son propre fichier de couleurs
    own.panelBackground = theme.background.darker(theme.isDark ? 120 : 104);
    return own;
}

void AgentRuns::applySettings(const TerminalSettings &terminal, const EditorSettings &editor, const Theme &theme)
{
    m_terminalSettings = terminal;
    m_editorSettings = editor;
    m_theme = terminalTheme(theme);
    for (const Run &run : std::as_const(m_runs))
        run.terminal->applySettings(terminal, editor, m_theme);
}

void AgentRuns::setReservedKeys(const QList<QKeySequence> &keys)
{
    m_reserved = keys;
    for (const Run &run : std::as_const(m_runs))
        run.terminal->setReservedKeys(keys);
}

const AgentRuns::Run *AgentRuns::find(const QString &path, const QString &dir) const
{
    const QString real = realDir(dir);
    const auto it = std::find_if(m_runs.cbegin(), m_runs.cend(),
                                 [&](const Run &run) { return run.path == path && run.dir == real; });
    return it == m_runs.cend() ? nullptr : &*it;
}

QString AgentRuns::start(const QString &path, const QString &agent, const QString &dir, const QString &task)
{
    if (const QString error = folderError(dir); !error.isEmpty())
        return error;
    const QString program = findProgram(m_program);
    if (program.isEmpty())
        return tr("opencode est introuvable : l'installer, ou donner son chemin dans config.json (opencode.program)");
    const QString real = realDir(dir);
    for (const Run &run : std::as_const(m_runs)) {
        if (run.dir == real && run.terminal->isRunning())
            return tr("%1 : l'agent %2 y travaille déjà").arg(shortened(real), run.agent);
    }
    if (runningCount() >= MaxRunning)
        return tr("%1 agents tournent déjà : en arrêter un d'abord").arg(MaxRunning);

    const Run *run = find(path, dir);
    if (!run) {
        auto *terminal = new TerminalPanel(m_terminals);
        terminal->applySettings(m_terminalSettings, m_editorSettings, m_theme);
        terminal->setReservedKeys(m_reserved);
        m_terminals->addWidget(terminal);
        RoundedPanel::install(terminal, QPalette::NoRole);   // QTermWidget peint son fond
        connect(terminal, &TerminalPanel::shellFinished, this, [this, terminal] {
            const auto it = std::find_if(m_runs.cbegin(), m_runs.cend(), [&](const Run &r) { return r.terminal == terminal; });
            if (it == m_runs.cend())
                return;
            const Run ended = *it;
            Q_EMIT changed();
            Q_EMIT finished(ended.path, ended.dir);
        });
        m_runs << Run{path, agent, real, terminal};
        run = &m_runs.constLast();
    }
    m_terminals->setCurrentWidget(run->terminal);
    run->terminal->startProgram(real, program, arguments(agent, task));
    Q_EMIT changed();
    return {};
}

void AgentRuns::stop(const QString &path, const QString &dir)
{
    if (const Run *run = find(path, dir))
        run->terminal->stop();
}

void AgentRuns::stopAll()
{
    for (const Run &run : std::as_const(m_runs))
        run.terminal->stop();
}

AgentRuns::State AgentRuns::state(const QString &path, const QString &dir) const
{
    const Run *run = find(path, dir);
    return !run ? State::None : run->terminal->isRunning() ? State::Running : State::Done;
}

TerminalPanel *AgentRuns::terminal(const QString &path, const QString &dir) const
{
    const Run *run = find(path, dir);
    return run ? run->terminal : nullptr;
}

int AgentRuns::runningCount(const QString &path) const
{
    return static_cast<int>(std::count_if(m_runs.cbegin(), m_runs.cend(), [&](const Run &run) {
        return (path.isEmpty() || run.path == path) && run.terminal->isRunning();
    }));
}

QStringList AgentRuns::runningAgents() const
{
    QStringList paths;
    for (const Run &run : m_runs) {
        if (run.terminal->isRunning() && !paths.contains(run.path))
            paths << run.path;
    }
    return paths;
}

void AgentRuns::forget(const QString &path, const QString &dir)
{
    const Run *run = find(path, dir);
    if (!run || run->terminal->isRunning())
        return;
    TerminalPanel *terminal = run->terminal;
    m_runs.removeIf([terminal](const Run &r) { return r.terminal == terminal; });
    m_terminals->removeWidget(terminal);
    delete terminal;
    Q_EMIT changed();
}

void AgentRuns::renameAgent(const QString &from, const QString &to)
{
    for (Run &run : m_runs) {
        if (run.path == from)
            run.path = to;
    }
}
