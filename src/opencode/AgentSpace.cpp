#include "opencode/AgentSpace.h"

#include "app/BackupStore.h"
#include "app/FileActions.h"
#include "app/FileSyncController.h"
#include "app/RecoveryOffer.h"
#include "config/Config.h"
#include "editor/AppColor.h"
#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/EditorTabs.h"
#include "opencode/AgentPanel.h"
#include "opencode/AgentRuns.h"
#include "opencode/AgentTree.h"
#include "opencode/NewAgentDialog.h"
#include "ui/DiskChangeBar.h"
#include "ui/FindBar.h"
#include "ui/MenuButton.h"
#include "ui/NoticeBar.h"
#include "ui/RoundedPanel.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

AgentSpace::AgentSpace(QMenu *menu, const QString &stateDir, const QString &globalDir, QWidget *parent)
    : AppSpace(menu, parent)
    , m_globalDir(globalDir)
    , m_treePanel(new QWidget(this))
    , m_tree(new AgentTree(m_treePanel))
    , m_editorArea(new QWidget(this))
    , m_diskBar(new DiskChangeBar(m_editorArea))
    , m_recoveryBar(new NoticeBar(m_editorArea))
    , m_tabs(new EditorTabs(m_editorArea))
    , m_columns(new EditorColumns(m_tabs, this))
    , m_findBar(new FindBar(m_editorArea))
    , m_panel(new AgentPanel(this))
    , m_fileSync(new FileSyncController(m_columns, m_diskBar, this))
    , m_backups(new BackupStore(stateDir, m_columns, this))
    , m_fileActions(new FileActions(m_columns, this))
    , m_watcher(new QFileSystemWatcher(this))
    , m_reloadTimer(new QTimer(this))
{
    m_askAgent = [this](const QString &project) -> NewAgent {
        NewAgentDialog dialog(project, this);
        if (dialog.exec() != QDialog::Accepted)
            return {};
        return {dialog.name(), dialog.inProject()};
    };
    m_askFolder = [this] {
        return QFileDialog::getExistingDirectory(this, tr("Dossier où lancer l'agent"),
                                                 m_project.isEmpty() ? QDir::homePath() : m_project);
    };
    m_confirm = [this](const QString &question) {
        QMessageBox box(QMessageBox::Warning, tr("Agents"), question, QMessageBox::Yes | QMessageBox::Cancel, this);
        box.setTextFormat(Qt::PlainText);
        box.button(QMessageBox::Yes)->setText(tr("Arrêter et fermer"));
        box.setDefaultButton(QMessageBox::Cancel);
        return box.exec() == QMessageBox::Yes;
    };
    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(200);
    m_findBar->hide();
    buildLayout();
    connectParts();
    RecoveryOffer::show(m_recoveryBar, m_backups);
    reload();
}

void AgentSpace::buildLayout()
{
    auto *title = new QLabel(tr("Opencode"), m_treePanel);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    auto *create = new QPushButton(tr("Nouvel agent…"), m_treePanel);
    connect(create, &QPushButton::clicked, this, &AgentSpace::newAgent);
    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    header->addWidget(menuButton());
    header->addWidget(title, 1);
    auto *treeLayout = new QVBoxLayout(m_treePanel);
    treeLayout->setContentsMargins(8, 8, 4, 8);
    treeLayout->setSpacing(6);
    treeLayout->addLayout(header);
    treeLayout->addWidget(m_tree, 1);
    treeLayout->addWidget(create);

    auto *editorLayout = new QVBoxLayout(m_editorArea);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(RoundedPanel::Gap);
    editorLayout->addWidget(m_recoveryBar);
    editorLayout->addWidget(m_diskBar);
    editorLayout->addWidget(m_tabs, 1);
    editorLayout->addWidget(m_findBar);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(m_treePanel);
    splitter->addWidget(m_editorArea);
    splitter->addWidget(m_panel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 1);
    splitter->setSizes({250, 520, 480});
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(RoundedPanel::Gap);
    splitter->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, RoundedPanel::Gap, 0);
    RoundedPanel::install(m_treePanel);
    RoundedPanel::install(m_tabs, QPalette::AlternateBase);
    RoundedPanel::install(m_findBar);
    RoundedPanel::install(m_diskBar, QPalette::NoRole);
    RoundedPanel::install(m_recoveryBar, QPalette::NoRole);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);
}

void AgentSpace::connectParts()
{
    connect(m_tree, &AgentTree::opened, m_tabs, &EditorTabs::openFile);
    connect(m_tree, &AgentTree::renameRequested, this, [this](const QString &path) {
        if (isFree(path))
            m_fileActions->renameKeeping(path, QStringLiteral(".md"));
    });
    connect(m_tree, &AgentTree::trashRequested, this, [this](const QString &path) {
        if (isFree(path))
            m_fileActions->trash(path);
    });
    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &AgentSpace::showEditor);
    connect(m_tabs, &EditorTabs::fileSaved, this, &AgentSpace::reload);
    connect(m_fileActions, &FileActions::created, this, [this](const QString &path) { m_tabs->openFile(path); });
    connect(m_fileActions, &FileActions::renamed, this, [this](const QString &from, const QString &to) {
        // Les dossiers suivent l'agent, sauf si son nom est écrit dans le fichier.
        const AgentCatalog::Entry *old = entryOf(from);
        const QString name = old && old->kind == AgentCatalog::Kind::Agent && old->project.isEmpty() ? old->name : QString();
        runs()->renameAgent(from, to);
        reload();
        const AgentCatalog::Entry *renamed = entryOf(to);
        if (!renamed || name.isEmpty() || renamed->name == name || !m_folders.contains(name))
            return;
        const QString newName = renamed->name;
        const QStringList folders = m_folders.take(name);
        setFolders(newName, folders);
    });
    connect(m_fileActions, &FileActions::changed, this, &AgentSpace::reload);
    connect(m_fileActions, &FileActions::errorOccurred, this, &AgentSpace::errorOccurred);
    connect(m_tabs, &EditorTabs::errorOccurred, this, &AgentSpace::errorOccurred);
    connect(m_fileSync, &FileSyncController::errorOccurred, this, &AgentSpace::errorOccurred);
    connect(m_fileSync, &FileSyncController::diskChanged, m_reloadTimer, qOverload<>(&QTimer::start));
    connect(m_fileSync, &FileSyncController::message, this, &AgentSpace::message);
    connect(m_findBar, &FindBar::message, this, &AgentSpace::message);

    connect(m_panel, &AgentPanel::runRequested, this, &AgentSpace::run);
    connect(m_panel, &AgentPanel::stopRequested, this,
            [this](const QString &folder) { runs()->stop(m_panel->agent()->path, folder); });
    connect(m_panel, &AgentPanel::openRequested, this, [this](const QString &folder) {
        const QString dir = AgentRuns::expanded(folder);
        if (QFileInfo(dir).isDir())
            Q_EMIT openFolderRequested(dir);
        else
            Q_EMIT message(tr("%1 : dossier introuvable").arg(folder));
    });
    connect(m_panel, &AgentPanel::agentRequested, this, [this](const QString &name) {
        // Celui du projet l'emporte sur celui du même nom qui vaut partout, comme pour opencode.
        const AgentCatalog::Entry *found = nullptr;
        for (const AgentCatalog::Entry &entry : std::as_const(m_entries)) {
            if (entry.kind == AgentCatalog::Kind::Agent && entry.name == name && (!found || !entry.project.isEmpty()))
                found = &entry;
        }
        if (found)
            m_tabs->openFile(QString(found->path));
        else
            Q_EMIT message(tr("Agent %1 introuvable").arg(name));
    });
    connect(m_panel, &AgentPanel::addFolderRequested, this, [this] {
        const QString dir = m_askFolder();
        if (dir.isEmpty() || !m_panel->agent())
            return;
        if (const QString error = AgentRuns::folderError(dir); !error.isEmpty()) {
            Q_EMIT message(error);
            return;
        }
        const AgentCatalog::Entry agent = *m_panel->agent();
        QStringList folders = foldersOf(agent);
        const QString folder = AgentRuns::shortened(QDir::cleanPath(AgentRuns::expanded(dir)));
        if (!folders.contains(folder))
            setFolders(agent.name, folders << folder);
        m_panel->setCurrentFolder(folder);
    });
    connect(m_panel, &AgentPanel::removeFolderRequested, this, [this](const QString &folder) {
        const AgentCatalog::Entry agent = *m_panel->agent();
        QStringList folders = foldersOf(agent);
        folders.removeAll(folder);
        runs()->forget(agent.path, folder);
        setFolders(agent.name, folders);
    });
    connect(runs(), &AgentRuns::changed, this, &AgentSpace::updateRunning);
    connect(runs(), &AgentRuns::finished, this, [this](const QString &path, const QString &dir) {
        const AgentCatalog::Entry *entry = entryOf(path);
        Q_EMIT message(tr("%1 a terminé dans %2").arg(entry ? entry->name : QFileInfo(path).completeBaseName(),
                                                      AgentRuns::shortened(dir)));
        m_reloadTimer->start();   // projet gardé affiché pour lui seul
    });
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, m_reloadTimer, qOverload<>(&QTimer::start));
    connect(m_reloadTimer, &QTimer::timeout, this, &AgentSpace::reload);
}

AgentRuns *AgentSpace::runs() const
{
    return m_panel->runs();
}

QString AgentSpace::title() const
{
    const EditorTab *editor = m_tabs->currentEditor();
    return editor ? editor->displayName() + QStringLiteral("[*] - ") + tr("Agents") : tr("Agents");
}

void AgentSpace::applySettings(const Config &config, const Theme &theme)
{
    Q_UNUSED(theme)   // l'appli a sa couleur
    const Theme own = AppColor::theme(config.appColor(AppColor::App::Agents));
    m_folders = config.agents().folders;
    m_tabs->applySettings(config.editor(), own);
    m_findBar->setTheme(own);
    runs()->setProgram(config.agents().program);
    runs()->applySettings(config.terminal(), config.editor(), own);
    m_panel->setTheme(own);
    reload();   // couleurs de la liste, dossiers
}

void AgentSpace::setReservedKeys(const QList<QKeySequence> &editor, const QList<QKeySequence> &terminal)
{
    m_tabs->setReservedKeys(editor);
    runs()->setReservedKeys(terminal);
}

bool AgentSpace::supports(const QString &command) const
{
    static const QStringList families = {
        QStringLiteral("editor:"), QStringLiteral("find-and-replace:"), QStringLiteral("pane:"),
        QStringLiteral("line-ending-selector:"), QStringLiteral("autocomplete-plus:"), QStringLiteral("snippets:")};
    static const QStringList single = {
        QStringLiteral("core:save"), QStringLiteral("core:close"), QStringLiteral("core:undo"), QStringLiteral("core:redo"),
        QStringLiteral("core:cut"), QStringLiteral("core:copy"), QStringLiteral("core:paste"), QStringLiteral("core:select-all"),
        QStringLiteral("go-to-line:toggle"), QStringLiteral("encoding-selector:show"), QStringLiteral("grammar-selector:show")};
    return single.contains(command)
        || std::any_of(families.cbegin(), families.cend(), [&](const QString &family) { return command.startsWith(family); });
}

void AgentSpace::focusMain()
{
    if (EditorTab *editor = m_tabs->currentEditor())
        editor->setFocus(Qt::ShortcutFocusReason);
    else
        m_tree->setFocus(Qt::ShortcutFocusReason);
}

bool AgentSpace::prepareClose()
{
    if (!m_tabs->confirmCloseAll())
        return false;
    if (const int count = runs()->runningCount(); count > 0) {
        if (!m_confirm(count == 1 ? tr("Un agent travaille encore. L'arrêter et fermer Inkwell ?")
                                  : tr("%1 agents travaillent encore. Les arrêter et fermer Inkwell ?").arg(count)))
            return false;
    }
    return true;
}

void AgentSpace::finishClose()
{
    runs()->stopAll();
    m_backups->finish();
}

void AgentSpace::setProject(const QString &dir)
{
    if (dir == m_project)
        return;
    m_project = dir;
    reload();
}

const AgentCatalog::Entry *AgentSpace::entryOf(const QString &path) const
{
    const auto it = std::find_if(m_entries.cbegin(), m_entries.cend(),
                                 [&](const AgentCatalog::Entry &entry) { return entry.path == path || entry.file == path; });
    return it == m_entries.cend() ? nullptr : &*it;
}

void AgentSpace::reload()
{
    // Projet d'un agent encore au travail : gardé tant qu'il tourne, même si le code est ailleurs.
    QStringList projects;
    if (!m_project.isEmpty())
        projects << m_project;
    const QStringList running = runs()->runningAgents();
    for (const AgentCatalog::Entry &entry : std::as_const(m_entries)) {
        if (!entry.project.isEmpty() && running.contains(entry.path) && !projects.contains(entry.project))
            projects << entry.project;
    }
    QList<AgentCatalog::Entry> entries = AgentCatalog::scan({}, m_globalDir);
    for (const QString &project : std::as_const(projects))
        entries << AgentCatalog::scan(project, m_globalDir);
    m_entries = entries;
    m_tree->setEntries(m_entries);
    updateRunning();
    showEditor(m_tabs->currentEditor());
    watch();
}

void AgentSpace::watch()
{
    QStringList dirs = AgentCatalog::watchedDirs({}, m_globalDir);
    if (!m_project.isEmpty())
        dirs << AgentCatalog::watchedDirs(m_project, m_globalDir);
    dirs.removeDuplicates();
    const QStringList watched = m_watcher->directories();
    QStringList gone, fresh;
    std::copy_if(watched.cbegin(), watched.cend(), std::back_inserter(gone), [&](const QString &d) { return !dirs.contains(d); });
    std::copy_if(dirs.cbegin(), dirs.cend(), std::back_inserter(fresh), [&](const QString &d) { return !watched.contains(d); });
    if (!gone.isEmpty())
        m_watcher->removePaths(gone);
    if (!fresh.isEmpty())
        m_watcher->addPaths(fresh);
}

QStringList AgentSpace::foldersOf(const AgentCatalog::Entry &agent) const
{
    return agent.project.isEmpty() ? m_folders.value(agent.name) : QStringList{AgentRuns::shortened(agent.project)};
}

void AgentSpace::setFolders(const QString &agent, const QStringList &folders)
{
    if (folders.isEmpty())
        m_folders.remove(agent);
    else
        m_folders.insert(agent, folders);
    showEditor(m_tabs->currentEditor());
    Q_EMIT foldersChanged(m_folders);
}

void AgentSpace::showEditor(EditorTab *editor)
{
    const QString path = editor ? editor->filePath() : QString();
    m_findBar->setEditor(editor);
    const AgentCatalog::Entry *entry = path.isEmpty() ? nullptr : entryOf(path);
    m_tree->setCurrentPath(entry ? entry->path : path);
    if (entry && entry->kind == AgentCatalog::Kind::Agent)
        m_panel->setAgent(*entry, foldersOf(*entry));
    else
        m_panel->setAgent({}, {});
    Q_EMIT currentEditorChanged();
}

void AgentSpace::updateRunning()
{
    QHash<QString, int> running;
    for (const QString &path : runs()->runningAgents())
        running.insert(path, runs()->runningCount(path));
    m_tree->setRunning(running);
    Q_EMIT badgeChanged(runs()->runningCount());
}

bool AgentSpace::isFree(const QString &path)
{
    if (runs()->runningCount(path) == 0)
        return true;
    Q_EMIT message(tr("Cet agent travaille encore : l'arrêter d'abord"));
    return false;
}

void AgentSpace::run(const QStringList &folders)
{
    if (!m_panel->agent())
        return;
    // La version à l'écran est celle qui part : enregistrée, puis relue.
    const QString path = m_panel->agent()->path;
    if (EditorTab *editor = m_tabs->findEditor(path); editor && editor->isModified()) {
        if (!m_tabs->save(editor))
            return;
    }
    reload();
    if (!m_panel->agent())
        return;
    const AgentCatalog::Entry agent = *m_panel->agent();
    if (agent.agent.isSubagent() || agent.agent.disabled)
        return;
    QStringList notes;
    for (const QString &name : agent.agent.calls()) {
        for (const EditorTab *editor : m_tabs->editors()) {
            const AgentCatalog::Entry *entry = entryOf(editor->filePath());
            if (editor->isModified() && entry && entry->name == name)
                notes << tr("%1 n'est pas enregistré : son ancienne version servira").arg(name);
        }
    }
    const QString task = m_panel->task();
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
        if (const QString error = runs()->start(agent.path, agent.name, folder, task); !error.isEmpty())
            notes << error;
    }
    if (!notes.isEmpty())
        Q_EMIT message(notes.join(QObject::tr(" ; ")));
}

QStringList AgentSpace::localAgents(const QString &folder)
{
    // Cherchés comme opencode, du dossier jusqu'à la racine du dépôt.
    QStringList names;
    QDir dir(QFileInfo(AgentRuns::expanded(folder)).canonicalFilePath());
    if (!AgentRuns::folderError(folder).isEmpty())
        return names;
    do {
        for (const AgentCatalog::Entry &entry : AgentCatalog::scan(dir.path(), {})) {
            if (entry.kind == AgentCatalog::Kind::Agent)
                names << entry.name;
        }
    } while (!QFileInfo::exists(dir.filePath(QStringLiteral(".git"))) && dir.cdUp());
    return names;
}

void AgentSpace::newAgent()
{
    const NewAgent agent = m_askAgent(QFileInfo(m_project).fileName());
    if (agent.name.isEmpty())
        return;
    const QString title = tr("Nouvel agent");
    if (!NewAgentDialog::isValidName(agent.name)) {
        Q_EMIT errorOccurred(title, tr("Nom refusé : lettres, chiffres, « - », « _ » et « . » seulement."));
        return;
    }
    const QString dir = AgentCatalog::agentsDir(agent.inProject ? m_project : QString(), m_globalDir);
    if (!QDir().mkpath(dir)) {
        Q_EMIT errorOccurred(title, tr("Impossible de créer le dossier %1").arg(dir));
        return;
    }
    m_fileActions->create(title, dir, agent.name + QStringLiteral(".md"), NewAgentDialog::content(agent.name));
    reload();
}
