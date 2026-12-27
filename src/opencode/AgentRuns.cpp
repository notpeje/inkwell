#include "opencode/AgentRuns.h"

#include "opencode/AgentTerminals.h"
#include "terminal/TerminalPanel.h"
#include "ui/RoundedPanel.h"

#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>

#include <algorithm>

AgentRuns::AgentRuns(QWidget *window)
    : QObject(window)
    , m_window(window)
{
    m_confirm = [this](const QString &question) {
        QMessageBox box(QMessageBox::Warning, tr("Agents"), question, QMessageBox::Yes | QMessageBox::Cancel, m_window);
        box.setTextFormat(Qt::PlainText);
        box.button(QMessageBox::Yes)->setText(tr("Arrêter et fermer"));
        box.setDefaultButton(QMessageBox::Cancel);
        return box.exec() == QMessageBox::Yes;
    };
}

QString AgentRuns::realDir(const QString &dir)
{
    const QString path = expanded(dir);
    const QString real = QFileInfo(path).canonicalFilePath();
    return real.isEmpty() ? QDir::cleanPath(path) : real;   // disparu : le terminal reste lisible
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

void AgentRuns::applySettings(const TerminalSettings &terminal, const EditorSettings &editor)
{
    m_terminalSettings = terminal;
    m_editorSettings = editor;
    for (const Run &run : std::as_const(m_runs))
        run.terminal->applySettings(terminal, editor, run.theme);
}

void AgentRuns::applyTheme(const AgentTerminals *host)
{
    for (Run &run : m_runs) {
        if (host->indexOf(run.terminal) < 0)
            continue;
        run.theme = host->theme();
        run.terminal->applySettings(m_terminalSettings, m_editorSettings, run.theme);
    }
}

void AgentRuns::moveTo(TerminalPanel *terminal, AgentTerminals *host)
{
    if (host->indexOf(terminal) < 0) {
        host->addWidget(terminal);   // quitte de lui-même l'autre pile
        applyTheme(host);
    }
    host->setCurrentWidget(terminal);
}

QStringList AgentRuns::localAgents(const QString &folder)
{
    // Cherchés comme opencode, du dossier jusqu'à la racine du dépôt.
    QStringList names;
    if (!folderError(folder).isEmpty())
        return names;
    QDir dir(realDir(folder));
    do {
        for (const AgentCatalog::Entry &entry : AgentCatalog::scan(dir.path(), {})) {
            if (entry.kind == AgentCatalog::Kind::Agent)
                names << entry.name;
        }
    } while (!QFileInfo::exists(dir.filePath(QStringLiteral(".git"))) && dir.cdUp());
    return names;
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
                                 [&](const Run &run) { return run.agent.path == path && run.dir == real; });
    return it == m_runs.cend() ? nullptr : &*it;
}

QString AgentRuns::start(const AgentCatalog::Entry &agent, const QString &dir, const QString &task, AgentTerminals *host)
{
    if (const QString error = folderError(dir); !error.isEmpty())
        return error;
    const QString program = findProgram(m_program);
    if (program.isEmpty())
        return tr("opencode est introuvable : l'installer, ou donner son chemin dans config.json (opencode.program)");
    const QString real = realDir(dir);
    for (const Run &run : std::as_const(m_runs)) {
        if (run.dir == real && run.terminal->isRunning())
            return tr("%1 : l'agent %2 y travaille déjà").arg(shortened(real), run.agent.name);
    }
    if (runningCount() >= MaxRunning)
        return tr("%1 agents tournent déjà : en arrêter un d'abord").arg(MaxRunning);

    TerminalPanel *terminal = this->terminal(agent.path, dir);
    if (!terminal) {
        terminal = new TerminalPanel(host);
        terminal->setReservedKeys(m_reserved);
        RoundedPanel::install(terminal, QPalette::NoRole);   // QTermWidget peint son fond
        connect(terminal, &TerminalPanel::outputReceived, this, &AgentRuns::outputReceived);
        connect(terminal, &TerminalPanel::shellFinished, this, [this, terminal] {
            const auto it = std::find_if(m_runs.cbegin(), m_runs.cend(), [&](const Run &r) { return r.terminal == terminal; });
            if (it == m_runs.cend())
                return;
            const Run ended = *it;
            Q_EMIT changed();
            Q_EMIT finished(ended.agent.name, ended.dir);
        });
        m_runs << Run{agent, real, terminal, {}};
    }
    for (Run &run : m_runs) {
        if (run.terminal == terminal)
            run.agent = agent;   // renommé ou modifié depuis le lancement précédent
    }
    m_last.insert(real, agent.path);
    ++m_launches[real];
    moveTo(terminal, host);
    terminal->startProgram(real, program, arguments(agent.name, task));
    Q_EMIT changed();
    return {};
}

QStringList AgentRuns::launch(const AgentCatalog::Entry &agent, const QStringList &folders, const QString &task,
                              AgentTerminals *host)
{
    QStringList notes;
    for (const QString &folder : folders) {
        if (agent.project.isEmpty()) {
            // Agent du même nom dans le dossier : opencode le préfère, ses règles ne sont pas celles d'ici.
            const QStringList local = localAgents(folder);
            if (local.contains(agent.name)) {
                notes << tr("%1 a son propre agent %2 : pas lancé, car c'est lui qui partirait").arg(folder, agent.name);
                continue;
            }
            for (const QString &name : agent.agent.calls()) {
                if (local.contains(name))
                    notes << tr("%1 a son propre agent %2 : c'est lui qui sera appelé").arg(folder, name);
            }
        }
        if (const QString error = start(agent, folder, task, host); !error.isEmpty())
            notes << error;
    }
    return notes;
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
        return (path.isEmpty() || run.agent.path == path) && run.terminal->isRunning();
    }));
}

std::optional<AgentCatalog::Entry> AgentRuns::runningIn(const QString &dir) const
{
    const QString real = realDir(dir);
    for (const Run &run : m_runs) {
        if (run.dir == real && run.terminal->isRunning())
            return run.agent;
    }
    return std::nullopt;
}

QList<AgentCatalog::Entry> AgentRuns::launched() const
{
    QList<AgentCatalog::Entry> agents;
    for (const Run &run : m_runs) {
        if (std::none_of(agents.cbegin(), agents.cend(),
                         [&](const AgentCatalog::Entry &entry) { return entry.path == run.agent.path; }))
            agents << run.agent;
    }
    return agents;
}

QStringList AgentRuns::runningAgents() const
{
    QStringList paths;
    for (const Run &run : m_runs) {
        if (run.terminal->isRunning() && !paths.contains(run.agent.path))
            paths << run.agent.path;
    }
    return paths;
}

QStringList AgentRuns::runningProjects() const
{
    QStringList projects;
    for (const Run &run : m_runs) {
        if (run.terminal->isRunning() && !run.agent.project.isEmpty() && !projects.contains(run.agent.project))
            projects << run.agent.project;
    }
    return projects;
}

bool AgentRuns::confirmClose()
{
    const int count = runningCount();
    return count == 0
        || m_confirm(count == 1 ? tr("Un agent travaille encore. L'arrêter et fermer Inkwell ?")
                                : tr("%1 agents travaillent encore. Les arrêter et fermer Inkwell ?").arg(count));
}

void AgentRuns::forget(const QString &path, const QString &dir)
{
    const Run *run = find(path, dir);
    if (!run || run->terminal->isRunning())
        return;
    TerminalPanel *terminal = run->terminal;
    m_runs.removeIf([terminal](const Run &r) { return r.terminal == terminal; });
    delete terminal;
    Q_EMIT changed();
}

void AgentRuns::renameAgent(const QString &from, const QString &to)
{
    for (Run &run : m_runs) {
        if (run.agent.path == from)
            run.agent.path = to;
    }
    for (QString &path : m_last) {
        if (path == from)
            path = to;
    }
}
