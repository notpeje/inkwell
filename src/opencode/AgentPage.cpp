#include "opencode/AgentPage.h"

#include "opencode/AgentPanel.h"
#include "opencode/AgentRuns.h"
#include "opencode/AgentTerminals.h"
#include "terminal/TerminalPanel.h"
#include "ui/RoundedPanel.h"

#include <QComboBox>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

AgentPage::AgentPage(AgentRuns *runs, const QString &globalDir, QWidget *parent)
    : QWidget(parent)
    , m_runs(runs)
    , m_globalDir(globalDir)
    , m_header(new QWidget(this))
    , m_agents(new QComboBox(m_header))
    , m_link(new QLabel(m_header))
    , m_rules(new QLabel(m_header))
    , m_note(new QLabel(m_header))
    , m_launch(new QWidget(m_header))
    , m_task(new QLineEdit(m_launch))
    , m_run(new QPushButton(m_launch))
    , m_terminals(new AgentTerminals(runs, this))
    , m_watcher(new QFileSystemWatcher(this))
    , m_reloadTimer(new QTimer(this))
{
    // Un nom long ne doit pas élargir la page.
    m_agents->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_agents->setMinimumContentsLength(8);
    m_agents->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_agents->setToolTip(tr("Agents du projet, et agents valables partout dont la liste de dossiers le contient"));
    m_link->setTextFormat(Qt::RichText);
    m_link->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_rules->setTextFormat(Qt::RichText);   // textes du fichier échappés
    m_rules->setWordWrap(true);
    m_rules->setToolTip(tr("Règles écrites dans ce fichier ; opencode.json peut en ajouter"));
    m_note->setTextFormat(Qt::PlainText);
    m_note->setWordWrap(true);
    m_task->setPlaceholderText(AgentPanel::defaultTask());
    m_task->setToolTip(tr("Ce que l'agent doit faire cette fois ; Entrée le lance à la racine du projet"));
    const QFontMetrics metrics = m_run->fontMetrics();
    m_run->setFixedWidth(std::max(metrics.horizontalAdvance(tr("Arrêter")), metrics.horizontalAdvance(tr("Lancer"))) + 32);

    auto *choice = new QHBoxLayout;
    choice->setSpacing(10);
    choice->addWidget(m_agents, 1);
    choice->addWidget(m_link);
    auto *launch = new QHBoxLayout(m_launch);
    launch->setContentsMargins(0, 0, 0, 0);
    launch->addWidget(m_task, 1);
    launch->addWidget(m_run);
    auto *header = new QVBoxLayout(m_header);
    header->setContentsMargins(14, 14, 14, 12);
    header->setSpacing(8);
    header->addWidget(m_note);
    header->addLayout(choice);
    header->addWidget(m_rules);
    header->addWidget(m_launch);
    // Le terminal a son panneau à lui, comme dans l'appli.
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(RoundedPanel::Gap);
    layout->addWidget(m_header);
    layout->addWidget(m_terminals, 1);
    layout->addStretch(0);   // sans terminal, l'en-tête reste en haut
    RoundedPanel::install(m_header);

    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(200);
    connect(m_reloadTimer, &QTimer::timeout, this, &AgentPage::reload);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, m_reloadTimer, qOverload<>(&QTimer::start));
    connect(m_watcher, &QFileSystemWatcher::fileChanged, m_reloadTimer, qOverload<>(&QTimer::start));
    connect(m_agents, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0 || index >= m_entries.size())
            return;
        m_path = m_entries.at(index).path;
        refresh();
        watch();
    });
    connect(m_link, &QLabel::linkActivated, this, [this] {
        const AgentCatalog::Entry *agent = current();
        Q_EMIT agentsRequested(agent && QFileInfo::exists(agent->path) ? agent->path : QString());
    });
    connect(m_task, &QLineEdit::returnPressed, this, &AgentPage::run);
    connect(m_run, &QPushButton::clicked, this, [this] {
        const AgentCatalog::Entry *agent = current();
        if (agent && m_runs->state(agent->path, m_project) == AgentRuns::State::Running)
            m_runs->stop(agent->path, m_project);
        else
            run();
    });
    connect(m_terminals, &AgentTerminals::widthWanted, this, &AgentPage::widthWanted);
    connect(m_runs, &AgentRuns::changed, this, &AgentPage::refresh, Qt::QueuedConnection);
}

QList<AgentCatalog::Entry> AgentPage::offered(const QString &project, const QString &globalDir,
                                              const QMap<QString, QStringList> &folders)
{
    if (project.isEmpty())
        return {};
    const auto launchable = [](const AgentCatalog::Entry &entry) {
        return entry.kind == AgentCatalog::Kind::Agent && !entry.agent.isSubagent() && !entry.agent.disabled;
    };
    QList<AgentCatalog::Entry> agents = AgentCatalog::scan(project, globalDir);
    agents.removeIf([&](const AgentCatalog::Entry &entry) { return !launchable(entry); });
    const QString root = AgentRuns::realDir(project);
    const QStringList local = AgentRuns::localAgents(project);
    for (const AgentCatalog::Entry &entry : AgentCatalog::scan({}, globalDir)) {
        const QStringList dirs = folders.value(entry.name);
        if (launchable(entry) && !local.contains(entry.name)
            && std::any_of(dirs.cbegin(), dirs.cend(), [&](const QString &dir) { return AgentRuns::realDir(dir) == root; }))
            agents << entry;
    }
    std::stable_partition(agents.begin(), agents.end(), [](const AgentCatalog::Entry &entry) { return entry.agent.isChief(); });
    return agents;
}

const AgentCatalog::Entry *AgentPage::current() const
{
    const auto it = std::find_if(m_entries.cbegin(), m_entries.cend(),
                                 [this](const AgentCatalog::Entry &entry) { return entry.path == m_path; });
    return it == m_entries.cend() ? nullptr : &*it;
}

void AgentPage::setProject(const QString &dir)
{
    if (dir == m_project)
        return;
    m_project = dir;
    m_path.clear();
    m_followed = 0;
    reload();
}

void AgentPage::setFolders(const QMap<QString, QStringList> &folders)
{
    m_folders = folders;
    reload();
}

void AgentPage::setTheme(const Theme &theme)
{
    m_theme = theme;
    m_terminals->setTheme(theme);
    refresh();
}

void AgentPage::reload()
{
    if (!isVisible())
        return;
    m_entries = offered(m_project, m_globalDir, m_folders);
    // Fichier disparu (autre branche Git) ou devenu impropre : tant que l'agent travaille, il
    // faut pouvoir le suivre et l'arrêter.
    m_leftover.clear();
    if (const auto running = m_project.isEmpty() ? std::nullopt : m_runs->runningIn(m_project);
        running && std::none_of(m_entries.cbegin(), m_entries.cend(),
                                [&](const AgentCatalog::Entry &entry) { return entry.path == running->path; })) {
        m_entries << *running;
        m_leftover = running->path;
    }
    // Le dernier lancé, ici ou dans l'appli ; un choix fait depuis à la main reste.
    if (const int launches = m_runs->launchCount(m_project); launches != m_followed || !current()) {
        m_followed = launches;
        m_path = m_runs->lastAgent(m_project);
    }
    if (!current())
        m_path = m_entries.isEmpty() ? QString() : m_entries.first().path;
    {
        const QSignalBlocker blocker(m_agents);
        m_agents->clear();
        for (const AgentCatalog::Entry &entry : std::as_const(m_entries)) {
            m_agents->addItem(entry.agent.isChief() ? tr("%1 (chef)").arg(entry.name) : entry.name);
            if (entry.path == m_path)
                m_agents->setCurrentIndex(m_agents->count() - 1);
        }
    }
    refresh();
    watch();
}

void AgentPage::watch()
{
    QStringList wanted;
    if (isVisible() && !m_project.isEmpty()) {
        wanted = AgentCatalog::watchedDirs({}, m_globalDir) + AgentCatalog::watchedDirs(m_project, m_globalDir);
        if (!m_path.isEmpty())   // réécrit en place, un fichier ne change pas son dossier
            wanted << m_path;
        wanted.removeDuplicates();
    }
    const QStringList watched = m_watcher->directories() + m_watcher->files();
    QStringList gone, fresh;
    std::copy_if(watched.cbegin(), watched.cend(), std::back_inserter(gone), [&](const QString &p) { return !wanted.contains(p); });
    std::copy_if(wanted.cbegin(), wanted.cend(), std::back_inserter(fresh), [&](const QString &p) { return !watched.contains(p); });
    if (!gone.isEmpty())
        m_watcher->removePaths(gone);
    if (!fresh.isEmpty())
        m_watcher->addPaths(fresh);
}

void AgentPage::refresh()
{
    if (!isVisible())   // le terminal est peut-être montré dans l'appli
        return;
    const AgentCatalog::Entry *agent = current();
    m_note->setText(m_project.isEmpty() ? tr("Aucun projet ouvert : un agent se lance dans un dossier.")
                                        : tr("Aucun agent à lancer dans ce projet."));
    m_note->setVisible(!agent);
    m_agents->setVisible(agent);
    m_launch->setVisible(agent);
    m_terminals->setVisible(agent);
    const bool hasFile = agent && QFileInfo::exists(agent->path);
    m_link->setVisible(!m_project.isEmpty());
    m_link->setText(QStringLiteral("<a style=\"color:%1\" href=\"agents\">%2</a>")
                        .arg(m_theme.accent().name(), hasFile ? tr("Ouvrir son fichier") : tr("Ouvrir l'appli Agents")));
    m_rules->setText(agent ? AgentPanel::rulesText(agent->agent, m_theme) : QString());
    m_rules->setVisible(!m_rules->text().isEmpty());
    if (!agent)
        return;
    const bool running = m_runs->state(agent->path, m_project) == AgentRuns::State::Running;
    const bool launchable = agent->path != m_leftover;
    m_task->setEnabled(launchable);
    m_run->setEnabled(launchable || running);
    m_run->setText(running ? tr("Arrêter") : tr("Lancer"));
    m_terminals->showRun(agent->path, m_project, tr("Pas encore lancé dans ce projet."));
}

void AgentPage::run()
{
    if (!current())
        return;
    QStringList notes;
    const QString path = m_path;
    if (m_prepare && !m_prepare(path, &notes))
        return;
    reload();   // la version du disque est celle qui part
    const AgentCatalog::Entry *found = current();
    if (!found || found->path != path) {
        Q_EMIT message(tr("Cet agent ne peut plus être lancé ici"));
        return;
    }
    const AgentCatalog::Entry agent = *found;
    const QString task = m_task->text().trimmed();
    notes += m_runs->launch(agent, {AgentRuns::shortened(m_project)}, task.isEmpty() ? AgentPanel::defaultTask() : task,
                            m_terminals);
    m_followed = m_runs->launchCount(m_project);
    if (!notes.isEmpty())
        Q_EMIT message(notes.join(QObject::tr(" ; ")));
}

void AgentPage::focusTask()
{
    if (!current() || !m_task->isEnabled()) {
        m_link->setFocus(Qt::ShortcutFocusReason);
        return;
    }
    m_task->setFocus(Qt::ShortcutFocusReason);
    m_task->selectAll();
}

int AgentPage::terminalWidth() const
{
    const TerminalPanel *terminal = m_runs->terminal(m_path, m_project);
    return terminal ? terminal->terminalWidth() : 0;
}

TerminalPanel *AgentPage::focusedTerminal() const
{
    return m_terminals->focusedTerminal();
}

void AgentPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    reload();
}

void AgentPage::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_reloadTimer->stop();
    watch();
}
