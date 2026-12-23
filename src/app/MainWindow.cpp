#include "app/MainWindow.h"

#include "ai/AiClient.h"
#include "ai/AiCommenter.h"
#include "ai/AiReviewer.h"
#include "app/AppSpace.h"
#include "app/BackupStore.h"
#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/FileSyncController.h"
#include "app/KeymapManager.h"
#include "app/MemoryTrimmer.h"
#include "app/RecoveryOffer.h"
#include "app/SearchController.h"
#include "app/SessionStore.h"

#include "config/Config.h"
#include "editor/Autocomplete.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/LineOps.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetLibrary.h"
#include "editor/SymbolList.h"
#include "git/GitGutter.h"
#include "git/GitRepository.h"
#include "lint/LintController.h"
#include "mail/MailSpace.h"
#include "notebook/BacklinkFinder.h"
#include "notebook/NotebookLocator.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NotebookArchive.h"
#include "notebook/NotebookTransfer.h"
#include "project/FileTree.h"
#include "project/FileWatcher.h"
#include "project/ProjectIndex.h"
#include "terminal/ScriptRunner.h"
#include "terminal/TerminalPanel.h"
#include "transfer/TransferSpace.h"
#include "ui/AppBar.h"
#include "ui/AppColorIndicator.h"
#include "ui/CommandPalette.h"
#include "ui/FileFinder.h"
#include "ui/LanguageSelector.h"
#include "ui/DiskChangeBar.h"
#include "ui/EditorStatus.h"
#include "ui/AiIndicator.h"
#include "ui/AiResultView.h"
#include "ui/BranchSelector.h"
#include "ui/GitBranchIndicator.h"
#include "ui/GitChangesView.h"
#include "ui/GitGraphView.h"
#include "ui/FindBar.h"
#include "ui/GoToLine.h"
#include "ui/LintIndicator.h"
#include "ui/SymbolSelector.h"
#include "ui/MemoryIndicator.h"
#include "ui/MarkdownView.h"
#include "ui/MenuButton.h"
#include "ui/NoticeBar.h"
#include "ui/RoundedPanel.h"
#include "ui/ThemeIndicator.h"
#include "ui/ToolTip.h"
#include "ui/SearchResultsView.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Sessions et copies de secours : dossier d'état, ou à côté d'un config.json donné (tests).
QString stateDir(const QString &configPath)
{
    return configPath.isEmpty() ? SessionStore::defaultStateDir()
                                : QFileInfo(configPath).absolutePath() + QStringLiteral("/state");
}

} // namespace

MainWindow::MainWindow(const QString &configPath, QWidget *parent)
    : QMainWindow(parent)
    , m_config(new Config(configPath.isEmpty() ? Config::defaultPath() : configPath, this))
    , m_commands(new CommandRegistry(this))
    , m_keymap(new KeymapManager(m_commands, this))
    , m_appBar(new AppBar(this))
    , m_spaces(new QStackedWidget(this))
    , m_splitter(new QSplitter(Qt::Horizontal, m_spaces))
    , m_mainMenu(std::make_unique<QMenu>())
    , m_treePanel(new QWidget(m_splitter))
    , m_fileTree(new FileTree(m_treePanel))
    , m_editorArea(new QWidget(m_splitter))
    , m_editorSplitter(new QSplitter(Qt::Horizontal, m_editorArea))
    , m_tabs(new EditorTabs(m_editorSplitter))
    , m_results(new SearchResultsView(m_editorSplitter))
    , m_findBar(new FindBar(m_editorArea))
    , m_search(new SearchController(m_findBar, m_results, m_tabs, this))
    , m_diskBar(new DiskChangeBar(m_editorArea))
    , m_fileSync(new FileSyncController(m_tabs, m_diskBar, this))
    , m_recoveryBar(new NoticeBar(m_editorArea))
    , m_notebookBar(new NoticeBar(m_editorArea))
    , m_backups(new BackupStore(stateDir(configPath), m_tabs, this))
    , m_sessions(std::make_unique<SessionStore>(stateDir(configPath)))
    , m_sessionTimer(new QTimer(this))
    , m_index(new ProjectIndex(this))
    , m_fileActions(new FileActions(m_tabs, this))
    , m_editorStatus(new EditorStatus(statusBar(), this))
    , m_trimmer(new MemoryTrimmer(this))
    , m_linter(new LintController(m_tabs, this))
    , m_gitGutter(new GitGutter(m_tabs, this))
    , m_gitPulse(new QTimer(this))
    , m_codeStatus(new QWidget(statusBar()))
    , m_lintIndicator(new LintIndicator(m_codeStatus))
    , m_gitIndicator(new GitBranchIndicator(m_codeStatus))
    , m_themeIndicator(new ThemeIndicator(m_codeStatus))
    , m_colorIndicator(new AppColorIndicator(statusBar()))
    , m_ai(new AiClient(this))
    , m_aiIndicator(new AiIndicator(m_ai, m_codeStatus))
    , m_snippets(std::make_unique<SnippetLibrary>(SnippetLibrary::pathNextTo(m_config->path())))
    , m_settingsWatcher(new FileWatcher(this))
    , m_notebookLocator(std::make_unique<NotebookLocator>(m_config, this))
    , m_notebookClaim(new NotebookClaim(this))
    , m_transfer(new NotebookTransfer(this, this))
{
    m_tabs->setSnippetLibrary(m_snippets.get());
    m_trimmer->watch(m_tabs);
    // Côté droit : les onglets et, à leur droite, la page de résultats (cachée tant
    // qu'il n'y a rien à montrer) ; la barre de recherche dessous.
    m_editorSplitter->addWidget(m_tabs);
    m_editorSplitter->addWidget(m_results);
    m_editorSplitter->setStretchFactor(0, 3);
    m_editorSplitter->setStretchFactor(1, 2);
    m_editorSplitter->setChildrenCollapsible(false);
    m_results->hide();
    auto *editorLayout = new QVBoxLayout(m_editorArea);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(RoundedPanel::Gap);
    editorLayout->addWidget(m_notebookBar);
    editorLayout->addWidget(m_recoveryBar);
    editorLayout->addWidget(m_diskBar);
    editorLayout->addWidget(m_editorSplitter, 1);
    editorLayout->addWidget(m_findBar);
    auto *treeLayout = new QVBoxLayout(m_treePanel);
    treeLayout->setContentsMargins(8, 8, 4, 8);
    treeLayout->setSpacing(6);
    // En-tête du panneau : bouton ☰ et nom du projet.
    m_treeMenuButton = new MenuButton(m_mainMenu.get(), m_treePanel);
    m_projectName = new QLabel(m_treePanel);
    m_projectName->setTextFormat(Qt::PlainText);
    m_projectName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // un nom long est coupé
    QFont bold = m_projectName->font();
    bold.setBold(true);
    m_projectName->setFont(bold);
    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    header->addWidget(m_treeMenuButton);
    header->addWidget(m_projectName, 1);
    treeLayout->addLayout(header);
    treeLayout->addWidget(m_fileTree, 1);
    m_splitter->addWidget(m_treePanel);
    m_splitter->addWidget(m_editorArea);
    m_splitter->setStretchFactor(0, 0);   // l'arbre garde sa largeur
    m_splitter->setStretchFactor(1, 1);   // les éditeurs prennent la place restante
    m_splitter->setSizes({250, 950});
    m_splitter->setChildrenCollapsible(false);
    // Panneaux flottants, séparés par le fond de la fenêtre.
    for (QSplitter *splitter : {m_splitter, m_editorSplitter})
        splitter->setHandleWidth(RoundedPanel::Gap);
    m_splitter->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, RoundedPanel::Gap, 0);
    RoundedPanel::install(m_treePanel);
    RoundedPanel::install(m_tabs, QPalette::AlternateBase);   // fond de l'éditeur
    RoundedPanel::install(m_results);
    RoundedPanel::install(m_findBar);
    RoundedPanel::install(m_diskBar, QPalette::NoRole);
    RoundedPanel::install(m_recoveryBar, QPalette::NoRole);
    RoundedPanel::install(m_notebookBar, QPalette::NoRole);
    connectNotebook();
    // Espaces de la fenêtre : le code, puis le cahier et les applis à leur premier affichage.
    m_spaces->addWidget(m_splitter);
    auto *central = new QWidget(this);
    auto *centralLayout = new QHBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    centralLayout->addWidget(m_appBar);
    centralLayout->addWidget(m_spaces, 1);
    setCentralWidget(central);
    connect(m_appBar, &AppBar::chosen, this, [this](AppBar::App app) {
        switch (app) {
        case AppBar::App::Code:
            m_commands->run(QStringLiteral("app:code"));
            break;
        case AppBar::App::Notebook:
            if (!inNotebook())
                m_commands->run(QStringLiteral("notebook:toggle"));
            break;
        case AppBar::App::Transfer:
            m_commands->run(QStringLiteral("app:transfer"));
            break;
        case AppBar::App::Mail:
            m_commands->run(QStringLiteral("app:mail"));
            break;
        }
    });

    // Arbre caché (aucun projet, ctrl-\\) : le bouton ☰ passe à gauche des onglets.
    m_tabsMenuButton = new MenuButton(m_mainMenu.get(), m_tabs);
    setTreeVisible(false);
    qApp->installEventFilter(this);
    connect(m_fileTree, &FileTree::fileActivated, this, &MainWindow::openFile);
    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &MainWindow::updateTitle);
    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &MainWindow::followMarkdown);
    connect(m_tabs, &EditorTabs::currentEditorChanged, m_findBar,
            [this](EditorTab *editor) { m_findBar->setEditor(editor); });
    connect(m_findBar, &FindBar::message, this, [this](const QString &text) { flash(text, MessageTime::Short); });
    connect(m_search, &SearchController::message, this, [this](const QString &text) { flash(text, MessageTime::Normal); });
    connect(m_search, &SearchController::errorOccurred, this, &MainWindow::showError);
    connect(m_search, &SearchController::resultsShown, this, [this] {
        hideSidePages(m_results);
        sizeSidePage(m_results);
    });
    connect(m_fileTree, &FileTree::searchInFolderRequested, m_search, &SearchController::searchInFolder);
    connectFileActions();
    // Commande dans le terminal, fichier ouvert réécrit : état Git relu, au plus toutes les 3 s.
    m_gitPulse->setSingleShot(true);
    m_gitPulse->setInterval(3000);
    connect(m_gitPulse, &QTimer::timeout, this, [this] {
        if (m_git)
            m_git->refresh();
    });
    connect(m_fileSync, &FileSyncController::diskChanged, this, [this] {
        if (!m_gitPulse->isActive())
            m_gitPulse->start();
    });
    connect(m_tabs, &EditorTabs::errorOccurred, this, &MainWindow::showError);
    connect(m_fileSync, &FileSyncController::errorOccurred, this, &MainWindow::showError);
    connect(m_fileSync, &FileSyncController::message, this, [this](const QString &text) { flash(text, MessageTime::Normal); });
    connect(m_tabs, &EditorTabs::fileSaved, this, &MainWindow::onFileSaved);
    connect(m_config, &Config::changed, this, &MainWindow::applyConfig);
    connect(m_keymap, &KeymapManager::shortcutsApplied, this, [this] {
        m_tabs->setReservedKeys(m_keymap->allShortcuts());
        if (m_notebook)
            m_notebook->setReservedKeys(m_keymap->allShortcuts());
        applyTerminalSettings();
    });

    // Onglets du projet retenus peu après chaque changement (et à la fermeture).
    m_sessionTimer->setSingleShot(true);
    m_sessionTimer->setInterval(1000);
    connect(m_sessionTimer, &QTimer::timeout, this, &MainWindow::saveSession);
    connect(m_tabs, &EditorTabs::currentEditorChanged, m_sessionTimer, qOverload<>(&QTimer::start));
    connect(m_tabs, &EditorTabs::editorOpened, m_sessionTimer, [this](EditorTab *editor) {
        connect(editor, &QObject::destroyed, m_sessionTimer, qOverload<>(&QTimer::start));
    });

    registerCommands();
    buildMenus();
    m_keymapWarnings = m_keymap->apply();   // défauts, même si config.json est illisible
    m_config->setKeymapHelp(m_keymap->configHelp());
    // Barre d'état : éditeur courant (EditorStatus), puis IA, branche Git et mémoire à droite.
    statusBar()->setContentsMargins(RoundedPanel::Gap, 3, RoundedPanel::Gap, 3);
    // Éléments du mode code, cachés ensemble dans le cahier.
    auto *codeStatus = new QHBoxLayout(m_codeStatus);
    codeStatus->setContentsMargins(0, 0, 0, 0);
    codeStatus->addWidget(m_lintIndicator);
    connect(m_linter, &LintController::updated, this, [this] {
        m_lintIndicator->show(m_linter->toolName(), m_linter->error(), m_tabs->currentEditor());
    });
    connect(m_lintIndicator, &StatusItem::clicked, this, [this] { goToProblem(1); });
    codeStatus->addWidget(m_aiIndicator);
    codeStatus->addWidget(m_gitIndicator);
    codeStatus->addWidget(m_themeIndicator);
    statusBar()->addPermanentWidget(m_codeStatus);
    statusBar()->addPermanentWidget(m_colorIndicator);
    connect(m_themeIndicator, &ThemeIndicator::themeChosen, this, &MainWindow::chooseTheme);
    connect(m_colorIndicator, &AppColorIndicator::colorChosen, this, &MainWindow::chooseAppColor);
    connect(m_colorIndicator, &AppColorIndicator::customRequested, this, &MainWindow::pickAppColor);
    statusBar()->addPermanentWidget(new MemoryIndicator(statusBar()));
    connect(m_tabs, &EditorTabs::currentEditorChanged, this, [this](EditorTab *editor) {
        if (inCode())
            m_editorStatus->setEditor(editor);
    });
    connect(m_editorStatus, &EditorStatus::languageClicked, this, &MainWindow::toggleLanguageSelector);
    connect(m_gitIndicator, &StatusItem::clicked, this, &MainWindow::toggleBranchSelector);
    connect(m_tabs, &EditorTabs::fileSaved, this, [this] {
        if (m_git)
            m_git->refresh();
    });
    statusBar()->setSizeGripEnabled(false);
    flash(tr("Prêt"), MessageTime::Short);
    reloadConfig();
    reloadSnippets();
    // Après reloadConfig, qui crée config.json : la référence est le fichier tel que lu.
    // snippets.json peut manquer : sa création sera vue comme un changement.
    m_settingsWatcher->watch(m_config->path());
    m_settingsWatcher->watch(m_snippets->userPath());
    connect(m_settingsWatcher, &FileWatcher::fileChanged, this, &MainWindow::onSettingsFileChanged);
    resize(1200, 800);
    updateTitle();
}

// Les onglets (enfants Qt) disparaissent avec la fenêtre, après la bibliothèque de
// snippets : ils ne s'en servent plus à ce moment-là.
MainWindow::~MainWindow() = default;

const QList<std::pair<QString, QStringList>> &MainWindow::menuLayout()
{
    static const QList<std::pair<QString, QStringList>> layout = {
        {tr("&Fichier"),
         {QStringLiteral("application:new-file"), QStringLiteral("application:open-file"),
          QStringLiteral("application:open-folder"), QStringLiteral("-"),
          QStringLiteral("fuzzy-finder:toggle-file-finder"), QStringLiteral("fuzzy-finder:toggle-buffer-finder"),
          QStringLiteral("symbols-view:toggle-file-symbols"), QStringLiteral("go-to-line:toggle"),
          QStringLiteral("-"), QStringLiteral("core:save"),
          QStringLiteral("core:save-as"), QStringLiteral("core:close"), QStringLiteral("-"),
          QStringLiteral("application:quit")}},
        {tr("É&dition"),
         {QStringLiteral("core:undo"), QStringLiteral("core:redo"), QStringLiteral("-"),
          QStringLiteral("core:cut"), QStringLiteral("core:copy"), QStringLiteral("core:paste"),
          QStringLiteral("-"), QStringLiteral("core:select-all"), QStringLiteral("-"),
          QStringLiteral("editor:toggle-line-comments"), QStringLiteral("editor:auto-indent"), QStringLiteral("-"),
          QStringLiteral("editor:move-line-up"),
          QStringLiteral("editor:move-line-down"), QStringLiteral("editor:duplicate-lines"),
          QStringLiteral("editor:delete-line"), QStringLiteral("editor:join-lines"), QStringLiteral("-"),
          QStringLiteral("line-ending-selector:convert-to-LF"), QStringLiteral("line-ending-selector:convert-to-CRLF"),
          QStringLiteral("-"), QStringLiteral("autocomplete-plus:activate"), QStringLiteral("snippets:available"),
          QStringLiteral("application:open-your-snippets")}},
        {tr("&Sélection"),
         {QStringLiteral("find-and-replace:select-next"), QStringLiteral("find-and-replace:select-all"),
          QStringLiteral("find-and-replace:select-skip"), QStringLiteral("find-and-replace:select-undo"),
          QStringLiteral("-"), QStringLiteral("editor:add-selection-above"),
          QStringLiteral("editor:add-selection-below"), QStringLiteral("editor:select-line"), QStringLiteral("-"),
          QStringLiteral("editor:consolidate-selections"), QStringLiteral("-"),
          QStringLiteral("linter:next-problem"), QStringLiteral("linter:previous-problem")}},
        {tr("&Rechercher"),
         {QStringLiteral("find-and-replace:show"), QStringLiteral("find-and-replace:show-replace"),
          QStringLiteral("project-find:show"),
          QStringLiteral("-"), QStringLiteral("find-and-replace:find-next"),
          QStringLiteral("find-and-replace:find-previous"), QStringLiteral("find-and-replace:find-next-selected"),
          QStringLiteral("find-and-replace:find-previous-selected"), QStringLiteral("-"),
          QStringLiteral("find-and-replace:use-selection-as-find-pattern"),
          QStringLiteral("find-and-replace:use-selection-as-replace-pattern"), QStringLiteral("-"),
          QStringLiteral("find-and-replace:replace-next"), QStringLiteral("find-and-replace:replace-all"),
          QStringLiteral("find-and-replace:find-all"), QStringLiteral("-"),
          QStringLiteral("find-and-replace:toggle-case-option"),
          QStringLiteral("find-and-replace:toggle-whole-word-option"),
          QStringLiteral("find-and-replace:toggle-regex-option")}},
        {tr("&Affichage"),
         {QStringLiteral("command-palette:toggle"), QStringLiteral("grammar-selector:show"),
          QStringLiteral("encoding-selector:show"), QStringLiteral("theme-selector:show"), QStringLiteral("-"),
          QStringLiteral("app:code"), QStringLiteral("notebook:toggle"), QStringLiteral("app:transfer"),
          QStringLiteral("app:mail"), QStringLiteral("app:color"), QStringLiteral("app-bar:toggle"), QStringLiteral("-"),
          QStringLiteral("notebook:new-drawing"), QStringLiteral("notebook:todo"),
          QStringLiteral("notebook:insert-drawing"), QStringLiteral("notebook:follow-link"),
          QStringLiteral("notebook:backlinks"), QStringLiteral("notebook:table"), QStringLiteral("notebook:ai-rewrite"),
          QStringLiteral("notebook:ai-draft"), QStringLiteral("-"),
          QStringLiteral("notebook:export"), QStringLiteral("notebook:import"), QStringLiteral("-"),
          QStringLiteral("tree-view:toggle"), QStringLiteral("terminal:toggle"), QStringLiteral("terminal:focus"),
          QStringLiteral("script:run"),
          QStringLiteral("markdown-preview:toggle"),
          QStringLiteral("git:changes"), QStringLiteral("git-diff:move-to-next-diff"),
          QStringLiteral("git-diff:move-to-previous-diff"), QStringLiteral("git-diff:revert-hunk"),
          QStringLiteral("git:graph"), QStringLiteral("git:switch-branch"),
          QStringLiteral("-"), QStringLiteral("pane:show-next-item"),
          QStringLiteral("pane:show-previous-item"), QStringLiteral("pane:show-next-recently-used-item"),
          QStringLiteral("pane:show-previous-recently-used-item")}},
    };
    return layout;
}

QString MainWindow::currentFolder() const
{
    if (!m_projectDir.isEmpty())
        return m_projectDir;
    EditorTab *editor = m_tabs->currentEditor();
    return editor && !editor->isUntitled() ? QFileInfo(editor->filePath()).absolutePath() : QString();
}

void MainWindow::flash(const QString &text, MessageTime time)
{
    statusBar()->showMessage(text, static_cast<int>(time));
}

void MainWindow::withEditor(const std::function<void(EditorTab *)> &fn)
{
    if (EditorTab *editor = textEditor())
        fn(editor);
}

void MainWindow::addEditorCommand(const QString &id, const QString &title, std::function<void(EditorTab *)> fn)
{
    m_commands->add(id, title, [this, id, fn = std::move(fn)] {
        if (!runDrawingCommand(id))
            withEditor(fn);
    });
}

void MainWindow::registerCommands()
{
    // Identifiants repris d'Atom/Pulsar ; raccourcis dans KeymapManager::defaultBindings.
    registerFileCommands();
    registerEditCommands();
    registerSelectionCommands();
    registerFindCommands();
    registerViewCommands();
    registerAiCommands();
    // Les raccourcis marchent aussi pour une commande absente des menus.
    addActions(m_commands->actions());
    updateCommandStates();
}

void MainWindow::registerFileCommands()
{
    CommandRegistry *c = m_commands;
    c->add(QStringLiteral("application:new-file"), tr("Nouveau fichier"), [this] { newFile(); });
    c->add(QStringLiteral("application:open-file"), tr("Ouvrir un fichier…"), [this] { chooseFile(); });
    c->add(QStringLiteral("application:open-folder"), tr("Ouvrir un dossier…"), [this] { chooseProject(); });
    c->add(QStringLiteral("core:save"), tr("Enregistrer"), [this] {
        if (inNotebook() && !m_notebookClaim->isHeld())
            loseNotebook();
        else
            activeTabs()->save(activeTabs()->currentEditor());
    });
    c->add(QStringLiteral("core:save-as"), tr("Enregistrer sous…"),
           [this] { m_tabs->saveAs(m_tabs->currentEditor()); });
    c->add(QStringLiteral("core:close"), tr("Fermer l'onglet"), [this] {
        if (inNotebook() && m_notebook->isTableShown())
            m_notebook->closeTable();
        else
            activeTabs()->closeCurrentTab();
    });
    c->add(QStringLiteral("application:quit"), tr("Quitter"), [this] { close(); });
    // Recherche floue.
    c->add(QStringLiteral("fuzzy-finder:toggle-file-finder"), tr("Trouver un fichier…"),
           [this] { showFileFinder(false); });
    c->add(QStringLiteral("fuzzy-finder:toggle-buffer-finder"), tr("Trouver un onglet ouvert…"),
           [this] { showFileFinder(true); });
    c->add(QStringLiteral("symbols-view:toggle-file-symbols"), tr("Aller à une fonction ou une classe…"),
           [this] { toggleSymbols(); });
    c->add(QStringLiteral("go-to-line:toggle"), tr("Aller à la ligne…"), [this] { toggleGoToLine(); });
}

void MainWindow::registerEditCommands()
{
    CommandRegistry *c = m_commands;
    addEditorCommand(QStringLiteral("core:undo"), tr("Annuler"), [](EditorTab *e) { e->undo(); });
    addEditorCommand(QStringLiteral("core:redo"), tr("Rétablir"), [](EditorTab *e) { e->redo(); });
    // Couper / copier / coller passent par le multi-curseur : une ligne par sélection.
    addEditorCommand(QStringLiteral("core:cut"), tr("Couper"), [](EditorTab *e) { e->multiCursor()->cut(); });
    // Depuis le menu, le focus peut être dans le terminal.
    c->add(QStringLiteral("core:copy"), tr("Copier"), [this] {
        if (m_terminal && m_terminal->hasTerminalFocus())
            m_terminal->copy();
        else if (!runDrawingCommand(QStringLiteral("core:copy")))
            withEditor([](EditorTab *e) { e->multiCursor()->copy(); });
    });
    c->add(QStringLiteral("core:paste"), tr("Coller"), [this] {
        if (m_terminal && m_terminal->hasTerminalFocus())
            m_terminal->paste();
        else if (!runDrawingCommand(QStringLiteral("core:paste")))
            withEditor([](EditorTab *e) { e->multiCursor()->paste(); });
    });
    addEditorCommand(QStringLiteral("core:select-all"), tr("Tout sélectionner"), [](EditorTab *e) { e->selectAll(); });

    // Lignes (toutes les sélections à la fois).
    addEditorCommand(QStringLiteral("editor:toggle-line-comments"), tr("Commenter / décommenter"),
                     [](EditorTab *e) { LineOps::toggleComments(e, e->commentSyntax()); });
    addEditorCommand(QStringLiteral("editor:auto-indent"), tr("Réindenter"), [this](EditorTab *e) {
        const Reindenter::Status status = LineOps::reindent(e, e->language());
        if (status == Reindenter::Status::Unsupported)
            flash(tr("Pas de réindentation pour ce langage"));
        else if (status == Reindenter::Status::Ambiguous)
            flash(tr("Réindentation impossible sans risquer de changer la structure : rien n'a été modifié"));
    });
    addEditorCommand(QStringLiteral("editor:move-line-up"), tr("Monter la ligne"),
                     [](EditorTab *e) { LineOps::moveLines(e, -1); });
    addEditorCommand(QStringLiteral("editor:move-line-down"), tr("Descendre la ligne"),
                     [](EditorTab *e) { LineOps::moveLines(e, 1); });
    addEditorCommand(QStringLiteral("editor:duplicate-lines"), tr("Dupliquer la ligne"),
                     [](EditorTab *e) { LineOps::duplicateLines(e); });
    addEditorCommand(QStringLiteral("editor:delete-line"), tr("Supprimer la ligne"),
                     [](EditorTab *e) { LineOps::deleteLines(e); });
    addEditorCommand(QStringLiteral("editor:join-lines"), tr("Joindre les lignes"),
                     [](EditorTab *e) { LineOps::joinLines(e); });
    // Fins de ligne (line-ending-selector de Pulsar ; aussi au clic dans la barre d'état).
    addEditorCommand(QStringLiteral("line-ending-selector:convert-to-LF"), tr("Fins de ligne : LF (Unix)"),
                     [](EditorTab *e) { e->setLineEndings(QsciScintilla::EolUnix); });
    addEditorCommand(QStringLiteral("line-ending-selector:convert-to-CRLF"), tr("Fins de ligne : CRLF (Windows)"),
                     [](EditorTab *e) { e->setLineEndings(QsciScintilla::EolWindows); });

    // Complétion et snippets (autocomplete-plus et snippets de Pulsar).
    addEditorCommand(QStringLiteral("autocomplete-plus:activate"), tr("Compléter le mot"),
                     [](EditorTab *e) { e->autocomplete()->activate(); });
    addEditorCommand(QStringLiteral("snippets:available"), tr("Insérer un snippet…"),
                     [](EditorTab *e) { e->autocomplete()->showSnippets(); });
    c->add(QStringLiteral("application:open-your-snippets"), tr("Mes snippets"), [this] { openUserSnippets(); });
}

void MainWindow::goToProblem(int step)
{
    EditorTab *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    if (const LintProblem *p = editor->goToProblem(step)) {
        flash(p->code.isEmpty() ? p->message : p->code + QStringLiteral(" : ") + p->message, MessageTime::Long);
        editor->setFocus(Qt::ShortcutFocusReason);
    } else {
        flash(tr("Aucun problème signalé"), MessageTime::Short);
    }
}

void MainWindow::registerSelectionCommands()
{
    addEditorCommand(QStringLiteral("find-and-replace:select-next"), tr("Sélectionner l'occurrence suivante"),
                     [](EditorTab *e) { e->multiCursor()->selectNext(); });
    addEditorCommand(QStringLiteral("find-and-replace:select-all"), tr("Sélectionner toutes les occurrences"),
                     [](EditorTab *e) { e->multiCursor()->selectAll(); });
    addEditorCommand(QStringLiteral("find-and-replace:select-skip"), tr("Passer cette occurrence"),
                     [](EditorTab *e) { e->multiCursor()->skipNext(); });
    addEditorCommand(QStringLiteral("find-and-replace:select-undo"), tr("Annuler la dernière sélection"),
                     [](EditorTab *e) { e->multiCursor()->undoSelection(); });
    addEditorCommand(QStringLiteral("editor:add-selection-above"), tr("Ajouter un curseur au-dessus"),
                     [](EditorTab *e) { e->multiCursor()->addSelectionAbove(); });
    addEditorCommand(QStringLiteral("editor:add-selection-below"), tr("Ajouter un curseur en dessous"),
                     [](EditorTab *e) { e->multiCursor()->addSelectionBelow(); });
    addEditorCommand(QStringLiteral("editor:select-line"), tr("Sélectionner la ligne"),
                     [](EditorTab *e) { LineOps::selectLines(e); });
    m_commands->add(QStringLiteral("linter:next-problem"), tr("Problème suivant"), [this] { goToProblem(1); });
    m_commands->add(QStringLiteral("linter:previous-problem"), tr("Problème précédent"), [this] { goToProblem(-1); });
    // Échap : ferme d'abord la barre de recherche, puis réduit les sélections.
    m_commands->add(QStringLiteral("editor:consolidate-selections"), tr("Une seule sélection"), [this] {
        if (!activeFindBar()->isHidden())
            activeFindBar()->closeBar();
        else if (!runDrawingCommand(QStringLiteral("editor:consolidate-selections")))
            withEditor([](EditorTab *e) { e->multiCursor()->consolidate(); });
    });
}

void MainWindow::registerFindCommands()
{
    // Rechercher / remplacer (FindBar), identifiants du paquet find-and-replace de Pulsar.
    CommandRegistry *c = m_commands;
    const auto f = [this] { return activeFindBar(); };   // celle de l'espace affiché
    auto find = [this, c](const char *id, const QString &title, std::function<void()> fn) {
        c->add(QLatin1String(id), title, [this, fn = std::move(fn)] {
            if (!inNotebook() || !m_notebook->focusTableFilter())   // tableau de fiches : son filtre
                fn();
        });
    };
    find("find-and-replace:show", tr("Rechercher…"), [f] { f()->showFind(); });
    find("find-and-replace:show-replace", tr("Remplacer…"), [f] { f()->showReplace(); });
    find("find-and-replace:find-next", tr("Occurrence suivante"), [f] { f()->findNext(); });
    find("find-and-replace:find-previous", tr("Occurrence précédente"), [f] { f()->findPrevious(); });
    find("find-and-replace:find-next-selected", tr("Chercher la sélection, vers le bas"),
         [f] { f()->findNextSelected(); });
    find("find-and-replace:find-previous-selected", tr("Chercher la sélection, vers le haut"),
         [f] { f()->findPreviousSelected(); });
    find("find-and-replace:use-selection-as-find-pattern", tr("Sélection comme motif"),
         [f] { f()->useSelectionAsFindPattern(); });
    find("find-and-replace:use-selection-as-replace-pattern", tr("Sélection comme remplacement"),
         [f] { f()->useSelectionAsReplacePattern(); });
    find("find-and-replace:replace-next", tr("Remplacer et passer au suivant"), [f] { f()->replaceNext(); });
    find("find-and-replace:replace-all", tr("Tout remplacer"), [this, f] {
        if (f()->scope() == FindBar::Scope::Folder)
            activeSearch()->replaceInFolder();
        else
            f()->replaceAll();
    });
    find("find-and-replace:find-all", tr("Sélectionner toutes les occurrences trouvées"),
         [f] { f()->selectAllMatches(); });
    find("find-and-replace:toggle-case-option", tr("Option : respecter la casse"), [f] { f()->toggleCaseSensitive(); });
    find("find-and-replace:toggle-whole-word-option", tr("Option : mot entier"), [f] { f()->toggleWholeWord(); });
    find("project-find:show", tr("Rechercher dans le projet…"), [this] { findInProject(); });
    find("find-and-replace:toggle-regex-option", tr("Option : expression régulière"), [f] { f()->toggleRegex(); });

}

void MainWindow::registerViewCommands()
{
    CommandRegistry *c = m_commands;
    c->add(QStringLiteral("tree-view:toggle"), tr("Afficher/masquer l'arborescence"), [this] { toggleFileTree(); });
    c->add(QStringLiteral("terminal:toggle"), tr("Afficher/masquer le terminal"), [this] { toggleTerminal(); });
    c->add(QStringLiteral("terminal:focus"), tr("Aller au terminal / à l'éditeur"), [this] { toggleTerminalFocus(); });
    c->add(QStringLiteral("notebook:toggle"), tr("Cahier / code"), [this] { toggleNotebook(); });
    c->add(QStringLiteral("app:code"), tr("Code"), [this] { showCode(); });
    c->add(QStringLiteral("app:transfer"), tr("Transferts de fichiers"), [this] { showTransfers(); });
    c->add(QStringLiteral("app:mail"), tr("Mail"), [this] { showMail(); });
    c->add(QStringLiteral("app:color"), tr("Couleur de l'appli…"), [this] { m_colorIndicator->showMenu(); });
    c->add(QStringLiteral("app-bar:toggle"), tr("Afficher/masquer la barre des applis"),
           [this] { m_appBar->setVisible(m_appBar->isHidden()); });
    // Commandes du cahier, grisées en mode code (updateCommandStates).
    const auto note = [this, c](const char *id, const QString &title, void (NotebookSpace::*run)()) {
        c->add(QLatin1String(id), title, [this, run] {
            if (inNotebook())
                (m_notebook->*run)();
        });
    };
    note("notebook:new-drawing", tr("Nouveau dessin…"), &NotebookSpace::newDrawing);
    note("notebook:insert-drawing", tr("Insérer un nouveau dessin…"), &NotebookSpace::insertDrawing);
    note("notebook:todo", tr("Liste de tâches"), &NotebookSpace::openTodo);
    note("notebook:follow-link", tr("Suivre le lien"), &NotebookSpace::followLinkAtCaret);
    note("notebook:backlinks", tr("Notes qui mènent ici…"), &NotebookSpace::toggleBacklinks);
    note("notebook:table", tr("Tableau des fiches"), &NotebookSpace::toggleTable);
    c->add(QStringLiteral("notebook:ai-rewrite"), tr("IA : réécrire la note"), [this] {
        if (inNotebook() && checkAiConfigured())
            m_notebook->rewriteWithAi(m_ai, m_config->ai());
    });
    c->add(QStringLiteral("notebook:ai-draft"), tr("IA : rédiger la fiche"), [this] {
        if (inNotebook() && checkAiConfigured())
            m_notebook->rewriteWithAi(m_ai, m_config->ai(), true);
    });
    c->add(QStringLiteral("notebook:export"), tr("Exporter le cahier (chiffré)…"), [this] { exportNotebook(); });
    c->add(QStringLiteral("notebook:import"), tr("Importer un cahier exporté…"), [this] { importNotebook(); });
    c->add(QStringLiteral("script:run"), tr("Exécuter le script"), [this] { runScript(); });
    c->add(QStringLiteral("markdown-preview:toggle"), tr("Afficher/masquer l'aperçu Markdown"), [this] { toggleMarkdown(); });
    c->add(QStringLiteral("git:changes"), tr("Relire et commiter les changements"), [this] { toggleGitChanges(); });
    c->add(QStringLiteral("git-diff:move-to-next-diff"), tr("Changement Git suivant"), [this] {
        if (!m_gitGutter->goToChange(1))
            flash(tr("Aucun changement Git dans ce fichier"), MessageTime::Short);
    });
    c->add(QStringLiteral("git-diff:move-to-previous-diff"), tr("Changement Git précédent"), [this] {
        if (!m_gitGutter->goToChange(-1))
            flash(tr("Aucun changement Git dans ce fichier"), MessageTime::Short);
    });
    c->add(QStringLiteral("git-diff:revert-hunk"), tr("Annuler le bloc modifié"), [this] { revertHunk(); });
    c->add(QStringLiteral("git:graph"), tr("Afficher/masquer le graphe Git"), [this] { toggleGitGraph(); });
    c->add(QStringLiteral("git:switch-branch"), tr("Changer de branche…"), [this] { toggleBranchSelector(); });
    c->add(QLatin1String(CommandPalette::ToggleId), tr("Palette de commandes…"), [this] { toggleCommandPalette(); });
    c->add(QStringLiteral("encoding-selector:show"), tr("Choisir l'encodage…"), [this] { m_editorStatus->showEncodingMenu(); });
    c->add(QStringLiteral("theme-selector:show"), tr("Choisir le thème…"), [this] { m_themeIndicator->showMenu(); });
    c->add(QStringLiteral("grammar-selector:show"), tr("Choisir le langage…"), [this] { toggleLanguageSelector(); });
    c->add(QStringLiteral("pane:show-next-item"), tr("Onglet suivant"), [this] { activeTabs()->showNextTab(); });
    c->add(QStringLiteral("pane:show-previous-item"), tr("Onglet précédent"), [this] { activeTabs()->showPreviousTab(); });
    c->add(QStringLiteral("pane:show-next-recently-used-item"), tr("Onglet utilisé avant"),
           [this] { activeTabs()->showNextRecentTab(); });
    c->add(QStringLiteral("pane:show-previous-recently-used-item"), tr("Onglet utilisé après"),
           [this] { activeTabs()->showPreviousRecentTab(); });
}

void MainWindow::registerAiCommands()
{
    CommandRegistry *c = m_commands;
    const QList<QAction *> actions = {
        c->add(QStringLiteral("ai:comment-selection"), tr("IA : commenter"), [this] { commentSelectionWithAi(); }),
        c->add(QStringLiteral("ai:explain-selection"), tr("IA : expliquer"),
               [this] { reviewSelectionWithAi(static_cast<int>(AiReviewer::Task::Explain)); }),
        c->add(QStringLiteral("ai:check-selection"), tr("IA : vérifier"),
               [this] { reviewSelectionWithAi(static_cast<int>(AiReviewer::Task::Check)); }),
    };
    m_tabs->setContextActions(actions);
    // Une requête à la fois : commandes IA grisées pendant qu'elle court.
    connect(m_ai, &AiClient::busyChanged, this, &MainWindow::updateCommandStates);
}

bool MainWindow::checkAiConfigured()
{
    if (m_config->ai().isConfigured())
        return true;
    flash(tr("IA non configurée : section « ai » de config.json (url, model, apiKey)"), MessageTime::Long);
    return false;
}

void MainWindow::commentSelectionWithAi()
{
    EditorTab *editor = m_tabs->currentEditor();
    if (!editor || !checkAiConfigured())
        return;
    if (!m_aiCommenter) {
        m_aiCommenter = new AiCommenter(m_ai, this);
        // Message gardé jusqu'au suivant pendant la requête, temporaire ensuite.
        connect(m_aiCommenter, &AiCommenter::message, this, [this](const QString &text) {
            if (m_aiCommenter->isBusy())
                statusBar()->showMessage(text);
            else
                flash(text, MessageTime::Long);
        });
    }
    m_aiCommenter->start(editor, m_config->ai());
}

void MainWindow::reviewSelectionWithAi(int task)
{
    EditorTab *editor = m_tabs->currentEditor();
    if (!editor || !checkAiConfigured())
        return;
    if (!m_aiReviewer) {
        m_aiReviewer = new AiReviewer(m_ai, this);
        connect(m_aiReviewer, &AiReviewer::message, this, [this](const QString &text) { flash(text, MessageTime::Long); });
        connect(m_aiReviewer, &AiReviewer::started, this, [this](const QString &title, const QString &origin) {
            AiResultView *page = ensureAiResult();
            page->showPending(title, origin);
            hideSidePages(page);
            if (page->isHidden()) {
                page->show();
                sizeSidePage(page);
            }
        });
        connect(m_aiReviewer, &AiReviewer::answered, this, [this](const QString &markdown) {
            if (m_aiResult)
                m_aiResult->showAnswer(markdown);
        });
        connect(m_aiReviewer, &AiReviewer::failed, this, [this](const QString &error) {
            if (m_aiResult && m_aiResult->isVisible())
                m_aiResult->showError(error);
            flash(error, MessageTime::Long);
        });
    }
    m_aiReviewer->start(editor, m_config->ai(), static_cast<AiReviewer::Task>(task));
}

AiResultView *MainWindow::ensureAiResult()
{
    if (m_aiResult)
        return m_aiResult;
    m_aiResult = new AiResultView(m_editorSplitter);
    RoundedPanel::install(m_aiResult);
    m_editorSplitter->addWidget(m_aiResult);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_aiResult), 2);
    m_aiResult->hide();
    m_aiResult->setTheme(Theme::byName(m_config->themeName()));
    connect(m_aiResult, &AiResultView::closeRequested, this, &MainWindow::closeAiResult);
    return m_aiResult;
}

void MainWindow::closeAiResult()
{
    if (!m_aiResult)
        return;
    const bool hadFocus = m_aiResult->isAncestorOf(QApplication::focusWidget());
    m_aiResult->hide();
    if (hadFocus)
        focusEditor();
}

void MainWindow::buildMenus()
{
    for (const auto &[title, ids] : menuLayout())
        m_commands->fillMenu(m_mainMenu->addMenu(title), ids);
}

void MainWindow::openProject(const QString &dir)
{
    if (dir != m_allowedNotebook && m_notebookLocator->contains(dir)) {
        offerNotebook(dir);
        return;
    }
    m_notebookBar->hide();
    m_projectDir = QDir(dir).absolutePath();
    m_fileTree->setRootPath(m_projectDir);
    setTreeVisible(true);
    m_projectName->setText(QFileInfo(m_projectDir).fileName());
    m_projectName->setToolTip(ToolTip::plain(m_projectDir));
    m_tabs->setDefaultDir(m_projectDir);
    m_index->setRoot(m_projectDir);   // parcouru au premier ctrl-p
    if (inCode())
        m_editorStatus->setProjectDir(m_projectDir);
    // Dépôt Git cherché une fois la fenêtre affichée (git lancé hors du démarrage).
    if (!m_git) {
        m_git = new GitRepository(this);
        m_gitIndicator->setRepository(m_git);
        m_fileTree->setGitRepository(m_git);
        m_gitGutter->setRepository(m_git);
        connect(m_git, &GitRepository::refreshed, this, [this] {
            if (m_gitChanges && !m_gitChanges->isHidden())
                m_gitChanges->reload();
        });
        connect(m_git, &GitRepository::changed, this, &MainWindow::onGitChanged);
    }
    QTimer::singleShot(0, m_git, [git = m_git, dir = m_projectDir] { git->setRoot(dir); });
    // Un shell déjà lancé suit le dossier ouvert, s'il attend à l'invite.
    if (m_terminal && m_terminal->isRunning() && !m_terminal->changeDir(m_projectDir))
        flash(tr("Terminal occupé : il reste dans son dossier"), MessageTime::Normal);
    updateTitle();
}

void MainWindow::openFile(const QString &path)
{
    m_tabs->openFile(path);
}

void MainWindow::openFileAt(const QString &path, const std::pair<int, int> &position)
{
    EditorTab *editor = m_tabs->openFile(path);
    if (editor && position.first > 0)
        editor->goTo(position.first - 1, position.second - 1);
}

void MainWindow::connectFileActions()
{
    connect(m_fileTree, &FileTree::newFileRequested, m_fileActions, &FileActions::newFile);
    connect(m_fileTree, &FileTree::newFolderRequested, m_fileActions, &FileActions::newFolder);
    connect(m_fileTree, &FileTree::renameRequested, m_fileActions, &FileActions::rename);
    connect(m_fileTree, &FileTree::trashRequested, m_fileActions, &FileActions::trash);
    connect(m_fileActions, &FileActions::errorOccurred, this, &MainWindow::showError);
    connect(m_fileActions, &FileActions::created, this, [this](const QString &path, bool isDir) {
        m_fileTree->reveal(path);
        if (!isDir)
            openFile(path);
    });
    connect(m_fileActions, &FileActions::renamed, this,
            [this](const QString &, const QString &to) { m_fileTree->reveal(to); });
    connect(m_fileActions, &FileActions::changed, this, [this] {
        if (m_git)
            m_git->refresh();
    });
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_notebook && !m_notebookClaim->isHeld())
        loseNotebook();
    // Onglets d'abord : enregistrer un fichier distant lance son envoi, que l'appli doit voir.
    if (!m_tabs->confirmCloseAll()) {
        event->ignore();
        return;
    }
    for (AppSpace *app : {m_transferSpace, m_mailSpace}) {
        if (app && !app->prepareClose()) {
            event->ignore();
            return;
        }
    }
    if (m_notebook && !m_notebook->prepareClose()) {
        event->ignore();
        return;
    }
    saveSession();
    m_sessionActive = false;
    m_backups->finish();   // tout est enregistré, ou abandonné exprès
    m_notebookClaim->release();
    event->accept();
}

void MainWindow::restoreSession(const QString &dir)
{
    const bool enabled = m_config->editor().restoreSession;
    const QString project = dir.isEmpty() && enabled ? m_sessions->last().project : dir;
    if (!project.isEmpty() && QFileInfo(project).isDir())
        openProject(project);
    if (!enabled || !m_notebookBar->isHidden())   // cahier proposé à la place
        return;
    openSessionFiles();
    m_sessionActive = true;
}

void MainWindow::openSessionFiles()
{
    const SessionStore::Session session = m_sessions->session(m_projectDir);
    EditorTab *current = nullptr;
    for (qsizetype i = 0; i < session.files.size(); ++i) {
        const SessionStore::File &file = session.files.at(i);
        if (!QFileInfo(file.path).isFile())
            continue;   // supprimé depuis
        EditorTab *editor = m_tabs->openFile(file.path);
        if (!editor)
            continue;
        editor->goTo(file.line, file.column);
        if (i == session.current)
            current = editor;
    }
    if (current)
        m_tabs->setCurrentWidget(current);
}

void MainWindow::saveSession()
{
    if (!m_sessionActive || !m_config->editor().restoreSession)
        return;
    SessionStore::Session session;
    session.project = m_projectDir;
    for (EditorTab *editor : m_tabs->editors()) {
        if (editor->isUntitled())
            continue;
        int line = 0;
        int column = 0;
        editor->getCursorPosition(&line, &column);
        if (editor == m_tabs->currentEditor())
            session.current = static_cast<int>(session.files.size());
        session.files << SessionStore::File{editor->filePath(), line, column};
    }
    m_sessions->save(session);
}

void MainWindow::offerRecovery()
{
    RecoveryOffer::show(m_recoveryBar, m_backups);
}

void MainWindow::paintEvent(QPaintEvent *event)
{
    QPainter(this).fillRect(event->rect(), RoundedPanel::backdrop());
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && m_git)
        m_git->refresh();
}

void MainWindow::toggleFileTree()
{
    if (inNotebook()) {
        m_notebook->toggleTree();
        return;
    }
    setTreeVisible(m_treePanel->isHidden());
}

void MainWindow::setTreeVisible(bool visible)
{
    m_treePanel->setVisible(visible);
    m_tabs->setLeadingWidget(visible ? nullptr : m_tabsMenuButton);
}

MenuButton *MainWindow::menuButton() const
{
    if (AppSpace *app = activeApp())
        return app->menuButton();
    if (inNotebook())
        return m_notebook->menuButton();
    return m_treePanel->isHidden() ? m_tabsMenuButton : m_treeMenuButton;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // Toute autre touche, un clic ou un changement de fenêtre (alt-tab) annule.
    switch (event->type()) {
    case QEvent::KeyPress:
        m_altAlone = static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt && isActiveWindow();
        break;
    case QEvent::ShortcutOverride:   // un raccourci (alt-f3) n'envoie pas de KeyPress
    case QEvent::MouseButtonPress:
    case QEvent::Wheel:
    case QEvent::WindowDeactivate:
        m_altAlone = false;
        break;
    case QEvent::KeyRelease:
        if (m_altAlone && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt) {
            m_altAlone = false;
            menuButton()->popup();
            return true;
        }
        break;
    default:
        break;
    }
    return QMainWindow::eventFilter(watched, event);
}

TerminalPanel *MainWindow::ensureTerminal()
{
    if (m_terminal)
        return m_terminal;
    m_terminal = new TerminalPanel(m_editorSplitter);
    RoundedPanel::install(m_terminal, QPalette::NoRole);   // QTermWidget peint son fond
    m_editorSplitter->addWidget(m_terminal);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_terminal), 2);
    m_terminal->hide();
    applyTerminalSettings();
    // exit ou ctrl-d : le panneau se ferme, le prochain ctrl-` relance un shell.
    connect(m_terminal, &TerminalPanel::outputReceived, this, [this] {
        if (!m_gitPulse->isActive())
            m_gitPulse->start();
    });
    connect(m_terminal, &TerminalPanel::shellFinished, this, [this] {
        const bool hadFocus = m_terminal->isAncestorOf(QApplication::focusWidget());
        m_terminal->hide();
        if (hadFocus || !QApplication::focusWidget())
            focusEditor();
    });
    return m_terminal;
}

void MainWindow::applyTerminalSettings()
{
    if (!m_terminal)
        return;
    m_terminal->applySettings(m_config->terminal(), m_config->editor(),
                              Theme::byName(m_config->themeName()));
    m_terminal->setReservedKeys(m_keymap->shortcuts(QStringLiteral("terminal:toggle"))
                                + m_keymap->shortcuts(QStringLiteral("terminal:focus"))
                                + m_keymap->shortcuts(QStringLiteral("notebook:toggle")));
}

void MainWindow::sizeSidePage(QWidget *page, int pageWidth)
{
    // Tailles données pour chaque page du séparateur (les cachées comptent aussi).
    const int width = m_editorSplitter->width();
    QList<int> sizes(m_editorSplitter->count(), 0);
    // Fenêtre rétrécie entre-temps : les éditeurs gardent au moins un cinquième.
    const int side = pageWidth > 0 ? std::min(pageWidth, width * 4 / 5) : width - width * 3 / 5;
    sizes[0] = width - side - m_editorSplitter->handleWidth();
    sizes[m_editorSplitter->indexOf(page)] = side;
    m_editorSplitter->setSizes(sizes);
}

void MainWindow::hideSidePages(const QWidget *keep)
{
    bool hadFocus = false;
    for (QWidget *page : std::initializer_list<QWidget *>{m_results, m_gitGraph, m_gitChanges, m_aiResult, m_markdown,
                                                        m_terminal}) {
        if (!page || page == keep || page->isHidden())
            continue;
        hadFocus = hadFocus || page->isAncestorOf(QApplication::focusWidget());
        if (page == m_results)
            m_search->closeResults();   // arrête aussi la recherche
        else
            page->hide();
    }
    if (hadFocus)
        focusEditor();
}

GitGraphView *MainWindow::ensureGitGraph()
{
    if (m_gitGraph)
        return m_gitGraph;
    m_gitGraph = new GitGraphView(m_editorSplitter);
    RoundedPanel::install(m_gitGraph);
    m_editorSplitter->addWidget(m_gitGraph);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_gitGraph), 2);
    m_gitGraph->hide();
    m_gitGraph->setTheme(Theme::byName(m_config->themeName()));
    connect(m_gitGraph, &GitGraphView::closeRequested, this, &MainWindow::closeGitGraph);
    connect(m_gitGraph, &GitGraphView::message, this, [this](const QString &text) { flash(text, MessageTime::Short); });
    return m_gitGraph;
}

GitChangesView *MainWindow::ensureGitChanges()
{
    if (m_gitChanges)
        return m_gitChanges;
    m_gitChanges = new GitChangesView(m_editorSplitter);
    RoundedPanel::install(m_gitChanges);
    m_editorSplitter->addWidget(m_gitChanges);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_gitChanges), 2);
    m_gitChanges->hide();
    m_gitChanges->setTheme(Theme::byName(m_config->themeName()));
    connect(m_gitChanges, &GitChangesView::closeRequested, this, &MainWindow::closeGitChanges);
    connect(m_gitChanges, &GitChangesView::message, this, [this](const QString &text) { flash(text, MessageTime::Short); });
    connect(m_gitChanges, &GitChangesView::errorOccurred, this,
            [this](const QString &error) { flash(tr("Git : %1").arg(error), MessageTime::Long); });
    connect(m_gitChanges, &GitChangesView::openRequested, this,
            [this](const QString &path, int line) { openFileAt(path, {line, 1}); });
    connect(m_gitChanges, &GitChangesView::repositoryChanged, this, [this] {
        if (m_git)
            m_git->refresh();
    });
    return m_gitChanges;
}

void MainWindow::toggleGitChanges()
{
    if (m_gitChanges && m_gitChanges->isVisible()) {
        closeGitChanges();
        return;
    }
    if (!m_git || !m_git->isRepository()) {
        flash(tr("Pas de dépôt Git dans le dossier ouvert"), MessageTime::Short);
        return;
    }
    GitChangesView *page = ensureGitChanges();
    page->setDir(m_git->topLevel());
    page->reload();
    hideSidePages(page);
    page->show();
    sizeSidePage(page);
    page->focusList();
}

void MainWindow::closeGitChanges()
{
    if (!m_gitChanges)
        return;
    const bool hadFocus = m_gitChanges->isAncestorOf(QApplication::focusWidget());
    m_gitChanges->hide();
    if (hadFocus)
        focusEditor();
}

MarkdownView *MainWindow::ensureMarkdown()
{
    if (m_markdown)
        return m_markdown;
    m_markdown = new MarkdownView(m_editorSplitter);
    RoundedPanel::install(m_markdown);
    m_editorSplitter->addWidget(m_markdown);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_markdown), 2);
    m_markdown->hide();
    m_markdown->setTheme(Theme::byName(m_config->themeName()));
    connect(m_markdown, &MarkdownView::closeRequested, this, &MainWindow::closeMarkdown);
    connect(m_markdown, &MarkdownView::message, this, [this](const QString &text) { flash(text, MessageTime::Normal); });
    connect(m_markdown, &MarkdownView::openRequested, this, &MainWindow::openFile);
    connect(m_markdown, &MarkdownView::externalRequested, this, [](const QUrl &url) { QDesktopServices::openUrl(url); });
    return m_markdown;
}

void MainWindow::toggleMarkdown()
{
    if (m_markdown && m_markdown->isVisible()) {
        closeMarkdown();
        return;
    }
    EditorTab *editor = m_tabs->currentEditor();
    if (!MarkdownView::supports(editor)) {
        flash(tr("L'onglet courant n'est pas du Markdown"), MessageTime::Short);
        return;
    }
    // Le focus reste à l'éditeur : l'aperçu suit la frappe.
    MarkdownView *page = ensureMarkdown();
    hideSidePages(page);
    page->show();
    sizeSidePage(page);
    page->setEditor(nullptr, {});   // cachée par une autre page : texte peut-être ancien
    page->setEditor(editor, m_projectDir);
}

void MainWindow::closeMarkdown()
{
    if (!m_markdown)
        return;
    const bool hadFocus = m_markdown->isAncestorOf(QApplication::focusWidget());
    m_markdown->hide();
    m_markdown->setEditor(nullptr, {});
    if (hadFocus)
        focusEditor();
}

void MainWindow::followMarkdown(EditorTab *current)
{
    if (!m_markdown || m_markdown->isHidden())
        return;
    if (MarkdownView::supports(current))
        m_markdown->setEditor(current, m_projectDir);
    else if (!m_tabs->editors().contains(m_markdown->editor()))
        closeMarkdown();
}

void MainWindow::revertHunk()
{
    flash(m_gitGutter->revertHunk() ? tr("Bloc rétabli (ctrl-z pour revenir)") : tr("Aucun changement Git sous le curseur"),
          MessageTime::Short);
}

void MainWindow::toggleGitGraph()
{
    if (m_gitGraph && m_gitGraph->isVisible()) {
        closeGitGraph();
        return;
    }
    if (!m_git || !m_git->isRepository()) {
        flash(tr("Pas de dépôt Git dans le dossier ouvert"), MessageTime::Short);
        return;
    }
    GitGraphView *graph = ensureGitGraph();
    graph->setDir(m_git->topLevel());
    updateWorkingChanges();
    graph->reload();
    hideSidePages(graph);
    graph->show();
    sizeSidePage(graph);
    graph->focusList();
}

void MainWindow::closeGitGraph()
{
    if (!m_gitGraph)
        return;
    const bool hadFocus = m_gitGraph->isAncestorOf(QApplication::focusWidget());
    m_gitGraph->hide();
    if (hadFocus)
        focusEditor();
}

void MainWindow::onGitChanged()
{
    if (m_gitChanges) {
        m_gitChanges->setDir(m_git->topLevel());   // autre projet : jamais le dépôt d'avant
        if (!m_git->isRepository())
            closeGitChanges();
    }
    if (!m_gitGraph || m_gitGraph->isHidden())
        return;
    if (!m_git->isRepository()) {
        m_gitGraph->setDir({});
        closeGitGraph();
        return;
    }
    m_gitGraph->setDir(m_git->topLevel());
    updateWorkingChanges();
    m_gitGraph->reload();
}

void MainWindow::updateWorkingChanges()
{
    const GitRepository::Status &status = m_git->status();
    const bool present = std::any_of(status.files.cbegin(), status.files.cend(),
                                     [](const GitRepository::FileStatus &f) { return f.index != '!'; });
    m_gitGraph->setWorkingChanges(present, status.oid);
}

void MainWindow::showTerminal()
{
    TerminalPanel *terminal = ensureTerminal();
    hideSidePages(terminal);
    // Largeur gardée d'une fois à l'autre : rétréci, le terminal couperait ses lignes.
    if (terminal->isHidden()) {
        terminal->show();
        sizeSidePage(terminal, terminal->terminalWidth());
    }
    if (!terminal->isRunning()) {
        const QString dir = currentFolder();
        terminal->start(dir.isEmpty() ? QDir::homePath() : dir);
    }
    terminal->focusTerminal();
}

void MainWindow::runScript()
{
    EditorTab *editor = m_tabs->currentEditor();
    auto supported = [this, editor] {
        if (editor && ScriptRunner::supports(editor->language()))
            return true;
        flash(tr("Exécution : fichiers Python et Bash seulement"), MessageTime::Short);
        return false;
    };
    if (!supported())
        return;
    if (editor->isModified() || editor->isUntitled() || !QFileInfo::exists(editor->filePath())) {
        // Enregistré sous un autre nom : le langage a pu changer.
        if (!m_tabs->save(editor) || !supported())
            return;
    }
    const std::optional<QString> command =
        ScriptRunner::command(editor->language(), editor->filePath(), editor->text(0).trimmed(), m_projectDir);
    if (!command) {
        flash(tr("Script non lancé : caractère de contrôle dans son nom ou sa ligne #!"), MessageTime::Long);
        return;
    }
    showTerminal();
    if (!m_terminal->run(*command))
        flash(tr("Terminal occupé : script non lancé"), MessageTime::Normal);
}

void MainWindow::toggleTerminal()
{
    if (m_terminal && m_terminal->isVisible()) {
        const bool hadFocus = m_terminal->hasTerminalFocus();
        m_terminal->hide();
        if (hadFocus)
            focusEditor();
    } else {
        showTerminal();
    }
}

void MainWindow::toggleTerminalFocus()
{
    if (m_terminal && m_terminal->isVisible() && m_terminal->hasTerminalFocus())
        focusEditor();
    else
        showTerminal();
}

void MainWindow::focusEditor()
{
    if (AppSpace *app = activeApp()) {
        app->focusMain();
        return;
    }
    if (inNotebook()) {
        m_notebook->focusEditor();
        return;
    }
    if (EditorTab *editor = m_tabs->currentEditor())
        editor->setFocus(Qt::ShortcutFocusReason);
    else
        m_tabs->setFocus(Qt::ShortcutFocusReason);
}

void MainWindow::chooseProject()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Ouvrir un dossier"), m_projectDir);
    if (dir.isEmpty())
        return;
    saveSession();   // celle du projet quitté
    openProject(dir);
    if (!m_notebookBar->isHidden())
        return;
    m_sessionActive = true;
    if (m_tabs->count() == 0 && m_config->editor().restoreSession)
        openSessionFiles();
}

void MainWindow::chooseFile()
{
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Ouvrir des fichiers"), m_projectDir);
    for (const QString &f : files)
        openFile(f);
}

void MainWindow::findInProject()
{
    if (inNotebook()) {
        m_notebook->findInNotebook();
        return;
    }
    const QString dir = currentFolder();
    m_search->searchInFolder(dir.isEmpty() ? QDir::currentPath() : dir);
}

void MainWindow::showFileFinder(bool openFilesOnly)
{
    if (inNotebook()) {
        dismissPopupsExcept(m_notebook->finder());
        m_notebook->toggleFinder(openFilesOnly);
        return;
    }
    if (!openFilesOnly)
        m_index->setRoot(currentFolder());
    if (!m_fileFinder)
        m_fileFinder = new FileFinder(m_tabs, m_index, this);
    dismissPopupsExcept(m_fileFinder);
    m_fileFinder->toggle(openFilesOnly ? FileFinder::Source::OpenFiles : FileFinder::Source::Project);
}

void MainWindow::toggleCommandPalette()
{
    if (!m_palette)
        m_palette = new CommandPalette(m_commands, m_keymap, this);
    dismissPopupsExcept(m_palette);
    m_palette->toggle();
}

void MainWindow::toggleLanguageSelector()
{
    EditorTab *editor = textEditor();
    if (!editor && !(m_languageSelector && m_languageSelector->isOpen()))
        return;
    if (!m_languageSelector)
        m_languageSelector = new LanguageSelector(this);
    dismissPopupsExcept(m_languageSelector);
    m_languageSelector->toggle(editor);
}

void MainWindow::toggleSymbols()
{
    EditorTab *editor = m_tabs->currentEditor();
    const bool open = m_symbolSelector && m_symbolSelector->isOpen();
    if (!open && (!editor || !SymbolList::supports(editor->language()))) {
        flash(tr("Liste des fonctions : fichiers Python et Bash seulement"), MessageTime::Short);
        return;
    }
    if (!m_symbolSelector)
        m_symbolSelector = new SymbolSelector(this);
    dismissPopupsExcept(m_symbolSelector);
    m_symbolSelector->toggle(editor);
}

void MainWindow::toggleGoToLine()
{
    if (!m_goToLine)
        m_goToLine = new GoToLine(this);
    dismissPopupsExcept(m_goToLine);
    m_goToLine->toggle(textEditor());
}

void MainWindow::toggleBranchSelector()
{
    const bool open = m_branchSelector && m_branchSelector->isOpen();
    if (!open && (!m_git || !m_git->isRepository())) {
        flash(tr("Pas de dépôt Git dans le dossier ouvert"), MessageTime::Short);
        return;
    }
    if (!m_branchSelector) {
        m_branchSelector = new BranchSelector(this);
        connect(m_branchSelector, &BranchSelector::message, this,
                [this](const QString &text) { flash(text, MessageTime::Normal); });
        connect(m_branchSelector, &BranchSelector::switched, this, [this] {
            if (m_git)
                m_git->refresh();
        });
    }
    dismissPopupsExcept(m_branchSelector);
    m_branchSelector->toggle(m_git ? m_git->topLevel() : QString());
}

void MainWindow::dismissPopupsExcept(const QWidget *keep)
{
    for (FuzzyPopup *popup : {static_cast<FuzzyPopup *>(m_fileFinder), static_cast<FuzzyPopup *>(m_palette),
                              static_cast<FuzzyPopup *>(m_languageSelector),
                              static_cast<FuzzyPopup *>(m_branchSelector), static_cast<FuzzyPopup *>(m_symbolSelector),
                              static_cast<FuzzyPopup *>(m_goToLine),
                              static_cast<FuzzyPopup *>(m_notebook ? m_notebook->finder() : nullptr),
                              static_cast<FuzzyPopup *>(m_notebook ? m_notebook->backlinkFinder() : nullptr)}) {
        if (popup && popup != keep && popup->isOpen())
            popup->dismiss();
    }
}

void MainWindow::showError(const QString &title, const QString &message)
{
    // Texte brut : un nom de fichier ne doit pas être lu comme du HTML.
    QMessageBox box(QMessageBox::Warning, title, message, QMessageBox::Ok, this);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

void MainWindow::updateTitle()
{
    EditorTab *code = m_tabs->currentEditor();
    m_fileTree->setCurrentFile(code && !code->isUntitled() ? code->filePath() : QString());
    EditorTab *editor = activeTabs()->currentEditor();
    if (AppSpace *app = activeApp()) {
        setWindowModified(false);
        setWindowTitle(app->title());
        return;
    }
    QStringList parts;
    if (editor)
        parts << editor->displayName() + QStringLiteral("[*]");   // [*] : marque « modifié »
    if (inNotebook())
        parts << tr("Cahier");
    else if (!m_projectDir.isEmpty())
        parts << QFileInfo(m_projectDir).fileName();
    // Les notes s'enregistrent seules : pas de marque.
    setWindowModified(editor && editor->isModified() && !inNotebook());
    // Le nom de l'application est ajouté par Qt (applicationDisplayName).
    setWindowTitle(parts.join(QStringLiteral(" — ")));
}

void MainWindow::reloadConfig()
{
    // Pas d'écran de configuration : le fichier, créé au premier lancement avec toutes
    // les options commentées, est le seul moyen de régler Inkwell.
    QString error;
    if (!m_config->ensureFileExists(&error))
        flash(tr("Configuration non créée : %1").arg(error), MessageTime::Long);
    // JSON invalide : les réglages en place sont gardés, l'erreur est signalée sans bloquer.
    if (!m_config->load()) {
        flash(tr("Configuration ignorée : %1").arg(m_config->lastError()), MessageTime::Long);
        return;
    }
    // applyConfig (signal changed) a déjà posé les raccourcis : leurs avertissements suivent.
    const QStringList warnings = m_config->warnings() + m_keymapWarnings;
    if (!warnings.isEmpty())
        flash(tr("Configuration : %1").arg(warnings.join(QStringLiteral(" ; "))), MessageTime::Long);
}

void MainWindow::chooseTheme(const QString &id)
{
    QString error;
    if (!m_config->writeTheme(id, &error)) {
        flash(tr("Thème non changé : %1").arg(error), MessageTime::Long);
        return;
    }
    reloadWrittenConfig();
}

void MainWindow::reloadWrittenConfig()
{
    // Comme onFileSaved : relu une seule fois.
    reloadConfig();
    m_settingsWatcher->watch(m_config->path());
}

void MainWindow::updateColorIndicator()
{
    m_colorIndicator->setVisible(!inCode());
    if (!inCode())
        m_colorIndicator->setColor(colorApp(), m_config->appColor(colorApp()));
}

void MainWindow::pickAppColor(AppColor::App app)
{
    auto *dialog = new QColorDialog(AppColor::color(m_config->appColor(app)), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Couleur de l'appli"));
    connect(dialog, &QColorDialog::colorSelected, this,
            [this, app](const QColor &color) { chooseAppColor(app, color.name()); });
    dialog->open();
}

void MainWindow::chooseAppColor(AppColor::App app, const QString &value)
{
    QString error;
    if (!m_config->writeAppColor(app, value, &error)) {
        flash(tr("Couleur non changée : %1").arg(error), MessageTime::Long);
        return;
    }
    reloadWrittenConfig();
}

void MainWindow::applyConfig()
{
    const Theme theme = Theme::byName(m_config->themeName());
    if (m_notebook)
        applyNotebookSettings();
    for (AppSpace *app : {m_transferSpace, m_mailSpace}) {
        if (app)
            app->applySettings(*m_config, theme);
    }
    m_appBar->setVisible(m_config->appBar());
    QApplication::setPalette(spaceTheme().applicationPalette());
    m_themeIndicator->setTheme(theme.name);
    updateColorIndicator();
    m_tabs->applySettings(m_config->editor(), theme);
    m_linter->setEnabled(m_config->editor().lint);
    m_findBar->setTheme(theme);
    m_results->setTheme(theme);
    m_fileTree->setTheme(theme);
    if (m_gitGraph)
        m_gitGraph->setTheme(theme);
    if (m_gitChanges)
        m_gitChanges->setTheme(theme);
    if (m_aiResult)
        m_aiResult->setTheme(theme);
    if (m_markdown)
        m_markdown->setTheme(theme);
    m_keymapWarnings = m_keymap->apply(m_config->keymap());   // puis applyTerminalSettings
    m_aiIndicator->setSettings(m_config->ai());
}

void MainWindow::onFileSaved(const QString &path)
{
    if (m_transferSpace)
        m_transferSpace->onFileSaved(path);
    // Relu tout de suite, et la référence du FileWatcher mise à jour : l'événement disque
    // de ce même enregistrement, qui arrive ensuite, ne relit pas une seconde fois.
    if (path == EditorTab::normalizedPath(m_config->path())) {
        reloadConfig();
        m_settingsWatcher->watch(m_config->path());
    } else if (path == EditorTab::normalizedPath(m_snippets->userPath())) {
        reloadSnippets();
        m_settingsWatcher->watch(m_snippets->userPath());
    }
}

void MainWindow::onSettingsFileChanged(const QString &path)
{
    if (path == m_config->path())
        reloadConfig();
    else if (path == m_snippets->userPath())
        reloadSnippets();
}

void MainWindow::reloadSnippets()
{
    if (!m_snippets->loadUser())
        flash(tr("Snippets ignorés : %1").arg(m_snippets->lastError()), MessageTime::Long);
    else if (!m_snippets->warnings().isEmpty())
        flash(tr("Snippets : %1").arg(m_snippets->warnings().join(QStringLiteral(" ; "))), MessageTime::Long);
}

void MainWindow::openUserSnippets()
{
    QString error;
    if (!m_snippets->ensureUserFile(&error)) {
        showError(tr("Snippets"), tr("Fichier non créé : %1").arg(error));
        return;
    }
    openFile(m_snippets->userPath());
}

// --- Cahier ---------------------------------------------------------------------

bool MainWindow::inNotebook() const
{
    return m_notebook && m_spaces->currentWidget() == m_notebook;
}

EditorTabs *MainWindow::activeTabs() const
{
    return inNotebook() ? m_notebook->tabs() : m_tabs;
}

EditorTab *MainWindow::textEditor() const
{
    if (activeApp())
        return nullptr;
    return inNotebook() ? m_notebook->textEditor() : m_tabs->currentEditor();
}

bool MainWindow::runDrawingCommand(const QString &id)
{
    return inNotebook() && m_notebook->runDrawingCommand(id);
}

FindBar *MainWindow::activeFindBar() const
{
    return inNotebook() ? m_notebook->findBar() : m_findBar;
}

SearchController *MainWindow::activeSearch() const
{
    return inNotebook() ? m_notebook->search() : m_search;
}

void MainWindow::newFile()
{
    if (inNotebook())
        m_notebook->newNote();   // nommée tout de suite, pour s'enregistrer seule
    else
        m_tabs->newFile();
}

void MainWindow::toggleNotebook()
{
    dismissPopupsExcept(nullptr);
    if (inNotebook()) {
        showCode();
    } else if (!m_notebookClaim->isPending()) {   // sinon, il arrive
        openNotebook();
    }
}

void MainWindow::openNotebook()
{
    QString error;
    const bool unset = m_config->notebook().path.isEmpty();
    const QString dir = m_notebookLocator->ensure(&error);
    if (unset && !dir.isEmpty())
        reloadNotebookPath();
    if (dir.isEmpty()) {
        if (!error.isEmpty())
            flash(tr("Cahier : %1").arg(error), MessageTime::Long);
        return;
    }
    if (m_notebook && !m_notebookClaim->isHeld())
        loseNotebook();
    if (m_notebook && m_notebookDir == dir) {
        m_notebook->saveAll();
        showSpace(m_notebook);
        return;
    }
    if (m_notebook) {   // autre dossier dans config.json depuis la dernière fois
        if (!m_notebook->prepareClose())
            return;
        dropNotebook();
    }
    m_notebookDir = dir;
    if (m_notebookClaim->acquire(notebookLockDir()))
        createNotebook();
}

QString MainWindow::notebookLockDir() const
{
    return NotebookSpace::stateDir(m_notebookDir);
}

bool MainWindow::canWriteNotebook()
{
    if (!m_notebookClaim->isHeld()) {
        // Pas tout de suite : appelé depuis le cahier, qui va être détruit.
        QMetaObject::invokeMethod(this, &MainWindow::loseNotebook, Qt::QueuedConnection);
        return false;
    }
    return true;
}

void MainWindow::createNotebook()
{
    const QString dir = m_notebookDir;
    if (const QString intruder = NotebookSpace::intruderInState(dir); !intruder.isEmpty()) {
        m_notebookClaim->release();
        flash(tr("Cahier refusé : %1 n'est pas un fichier ordinaire").arg(intruder), MessageTime::Long);
        return;
    }
    m_notebook = new NotebookSpace(dir, m_mainMenu.get(), m_spaces);
    m_spaces->addWidget(m_notebook);
    m_trimmer->watch(m_notebook->tabs());
    m_notebook->setGuard([this] { return canWriteNotebook(); });
    connect(m_notebook, &NotebookSpace::currentEditorChanged, this, [this] {
        if (!inNotebook())
            return;
        m_editorStatus->setEditor(textEditor());
        updateTitle();
    });
    connect(m_notebook, &NotebookSpace::message, this, [this](const QString &text) { flash(text, MessageTime::Normal); });
    connect(m_notebook, &NotebookSpace::errorOccurred, this, &MainWindow::showError);
    connect(m_notebook, &NotebookSpace::rewritingChanged, this, &MainWindow::updateCommandStates);
    m_notebook->tabs()->setContextActions({m_commands->action(QStringLiteral("notebook:ai-rewrite")),
                                           m_commands->action(QStringLiteral("notebook:ai-draft"))});
    m_notebook->setSnippetLibrary(m_snippets.get());
    m_notebook->setReservedKeys(m_keymap->allShortcuts());
    applyNotebookSettings();
    m_notebook->restore();
    showSpace(m_notebook);
}

void MainWindow::dropNotebook()
{
    if (inNotebook())
        showSpace(m_splitter);
    // Mis à zéro d'abord : la destruction des onglets émet encore des signaux.
    m_notebook->disconnect(this);
    delete std::exchange(m_notebook, nullptr);
}

bool MainWindow::yieldNotebook()
{
    if (m_notebookBusy)   // question ouverte, ou copie en cours
        return false;
    if (!m_notebook)
        return true;
    if (!m_notebookClaim->isHeld()) {
        loseNotebook();
        return true;
    }
    // Un dialogue ou un menu du cahier est peut-être ouvert, ou une note en conflit.
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget() || !m_notebook->saveAll()
        || !m_notebook->prepareClose())
        return false;
    dropNotebook();
    flash(tr("Cahier passé dans une autre fenêtre"), MessageTime::Normal);
    return true;
}

void MainWindow::loseNotebook()
{
    // Dialogue ouvert depuis le cahier : le garder en vie, la prochaine écriture rappellera.
    if (!m_notebook || QApplication::activeModalWidget())
        return;
    m_notebook->abandon();
    dropNotebook();
    m_notebookClaim->release();
    flash(tr("Cahier repris par une autre fenêtre ; le texte non enregistré y sera proposé à la prochaine ouverture"),
          MessageTime::Long);
}

void MainWindow::reloadNotebookPath()
{
    reloadConfig();
    m_settingsWatcher->watch(m_config->path());
}

void MainWindow::exportNotebook()
{
    if (!m_notebook)
        return;
    if (!m_notebook->saveAll())
        return;
    const QString name = QStringLiteral("cahier-%1.tar.gpg").arg(QDate::currentDate().toString(Qt::ISODate));
    // La question « remplacer ? » compare aussi les dates : posée par NotebookTransfer.
    const QString file = QFileDialog::getSaveFileName(this, tr("Exporter le cahier"), QDir::home().filePath(name),
                                                      tr("Cahier exporté (*.tar.gpg)"));
    if (!file.isEmpty())
        m_transfer->exportTo(m_notebookDir, file);
}

void MainWindow::importNotebook()
{
    const QString file = QFileDialog::getOpenFileName(this, tr("Importer un cahier exporté"), QDir::homePath(),
                                                      tr("Cahier exporté (*.tar.gpg *.gpg)"));
    if (!file.isEmpty())
        importNotebook(file);
}

void MainWindow::importNotebook(const QString &file)
{
    QString dir = m_notebookLocator->configured();
    const bool unset = dir.isEmpty();
    if (unset) {
        dir = QDir::home().filePath(QStringLiteral("cahier"));
        if (QFileInfo::exists(dir) && !QDir(dir).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
            dir += QStringLiteral("-importe");
    } else if (const QString error = NotebookLocator::folderError(dir); !error.isEmpty()) {
        flash(tr("Cahier : %1").arg(error), MessageTime::Long);
        return;
    }
    if (const QString real = QFileInfo(dir).canonicalFilePath(); !real.isEmpty())
        dir = real;

    // Personne ne doit écrire dans le cahier remplacé : fermé ici, et pris aux autres fenêtres.
    QDateTime newest;
    const bool shown = inNotebook();
    if (m_notebook) {
        if (!m_notebook->saveAll() || !m_notebook->prepareClose())
            return;
        newest = NotebookArchive::newestNote(m_notebook->dir());
        dropNotebook();
    } else if (QFileInfo::exists(dir)) {
        m_notebookDir = dir;
        if (!m_notebookClaim->acquire(notebookLockDir())) {
            m_notebookClaim->release();
            flash(tr("Cahier ouvert dans une autre fenêtre : l'y fermer d'abord"), MessageTime::Long);
            return;
        }
        newest = NotebookArchive::newestNote(dir);
    }
    m_notebookBusy = true;
    const bool imported = m_transfer->importFrom(file, dir, newest);
    m_notebookBusy = false;
    m_notebookClaim->release();
    if (!imported) {
        if (shown)
            openNotebook();   // rien n'a changé : le cahier revient
        return;
    }
    QString error;
    if (unset && !m_config->writeNotebookPath(dir, &error)) {
        showError(tr("Importer un cahier"), error);
        return;
    }
    if (unset)
        reloadNotebookPath();
    openNotebook();
}

void MainWindow::notebookRefused(NotebookClaim::Refusal reason)
{
    switch (reason) {
    case NotebookClaim::Refusal::Kept:
        flash(tr("L'autre fenêtre garde le cahier : une question ou une note en conflit y attend une réponse"),
              MessageTime::Long);
        break;
    case NotebookClaim::Refusal::Error:
        flash(tr("Cahier : impossible d'écrire dans %1").arg(notebookLockDir()), MessageTime::Long);
        break;
    case NotebookClaim::Refusal::NoAnswer:
        if (m_notebookLocator->confirm(tr("La fenêtre qui tient le cahier ne répond pas.\n\nReprendre le cahier ici ? "
                                          "Elle ne pourra plus y écrire ; ce qu'elle n'a pas enregistré restera dans "
                                          "les copies de secours."))
            && m_notebookClaim->force(notebookLockDir()))
            createNotebook();
        break;
    }
}

void MainWindow::applyNotebookSettings()
{
    m_notebook->applySettings(m_config->editor(), AppColor::theme(m_config->notebook().theme));
}

Theme MainWindow::spaceTheme() const
{
    return inCode() ? Theme::byName(m_config->themeName()) : AppColor::theme(m_config->appColor(colorApp()));
}

AppColor::App MainWindow::colorApp() const
{
    if (inNotebook())
        return AppColor::App::Notebook;
    return activeApp() == m_mailSpace ? AppColor::App::Mail : AppColor::App::Transfer;
}

void MainWindow::showSpace(QWidget *space)
{
    m_spaces->setCurrentWidget(space);
    const bool notebook = inNotebook();
    const AppSpace *app = activeApp();
    m_appBar->setCurrent(notebook ? AppBar::App::Notebook
                         : !app   ? AppBar::App::Code
                         : app == m_mailSpace ? AppBar::App::Mail : AppBar::App::Transfer);
    QApplication::setPalette(spaceTheme().applicationPalette());
    m_codeStatus->setVisible(!notebook && !app);
    updateColorIndicator();
    m_editorStatus->setProjectDir(notebook ? m_notebook->dir() : m_projectDir);
    m_editorStatus->setEditor(textEditor());
    updateCommandStates();
    updateTitle();
    focusEditor();
}

// --- Applis ---------------------------------------------------------------------

AppSpace *MainWindow::activeApp() const
{
    return qobject_cast<AppSpace *>(m_spaces->currentWidget());
}

bool MainWindow::inCode() const
{
    return m_spaces->currentWidget() == m_splitter;
}

void MainWindow::showCode()
{
    dismissPopupsExcept(nullptr);
    if (inNotebook())
        m_notebook->saveAll();
    showSpace(m_splitter);
}

void MainWindow::showTransfers()
{
    if (!m_transferSpace) {
        auto *space = new TransferSpace(m_mainMenu.get(), m_spaces);
        space->setOpenCheck([this](const QString &path) { return m_tabs->findEditor(path) != nullptr; });
        addApp(m_transferSpace = space);
    }
    showApp(m_transferSpace);
}

void MainWindow::showMail()
{
    if (!m_mailSpace) {
        addApp(m_mailSpace = new MailSpace(m_mainMenu.get(), m_spaces));
        connect(m_mailSpace, &AppSpace::badgeChanged, m_appBar->button(AppBar::App::Mail), &AppButton::setBadge);
    }
    showApp(m_mailSpace);
}

void MainWindow::addApp(AppSpace *app)
{
    m_spaces->addWidget(app);
    connect(app, &AppSpace::message, this, [this](const QString &text) { flash(text, MessageTime::Long); });
    connect(app, &AppSpace::errorOccurred, this, &MainWindow::showError);
    connect(app, &AppSpace::settingsRequested, this, &MainWindow::openSettings);
    connect(app, &AppSpace::openFileRequested, this, [this](const QString &path) {
        showCode();
        openFile(path);
        focusEditor();
    });
    app->applySettings(*m_config, Theme::byName(m_config->themeName()));
}

void MainWindow::showApp(AppSpace *app)
{
    dismissPopupsExcept(nullptr);
    if (inNotebook())
        m_notebook->saveAll();
    showSpace(app);
}

void MainWindow::openSettings(const QString &section)
{
    QString error;
    if (!m_config->ensureSection(section, &error)) {
        showError(tr("Configuration"), error);
        return;
    }
    showCode();
    openFileAt(m_config->path(), {m_config->sectionLine(section), 1});
    focusEditor();
}

void MainWindow::updateCommandStates()
{
    // Commandes sans objet dans le cahier : familles entières, puis cas isolés.
    static const QStringList families = {
        QStringLiteral("terminal:"), QStringLiteral("script:"), QStringLiteral("git:"),
        QStringLiteral("git-diff:"), QStringLiteral("linter:"), QStringLiteral("ai:")};
    static const QStringList single = {
        QStringLiteral("application:open-file"), QStringLiteral("application:open-folder"),
        QStringLiteral("application:open-your-snippets"), QStringLiteral("core:save-as"),
        QStringLiteral("markdown-preview:toggle"),
        QStringLiteral("symbols-view:toggle-file-symbols"), QStringLiteral("theme-selector:show")};
    const bool notebook = inNotebook();
    for (const QString &id : m_commands->ids()) {
        if (id == QLatin1String("app:color")) {   // le code suit son thème
            m_commands->action(id)->setEnabled(!inCode());
            continue;
        }
        // Appli affichée : seulement ce qui vaut pour toute la fenêtre. Un raccourci désactivé
        // laisse sa touche aux champs de l'appli (ctrl-c, ctrl-z…).
        if (activeApp()) {
            static const QStringList global = {
                QStringLiteral("application:quit"), QStringLiteral("notebook:toggle"),
                QStringLiteral("app-bar:toggle"), QLatin1String(CommandPalette::ToggleId)};
            m_commands->action(id)->setEnabled(global.contains(id) || id.startsWith(QLatin1String("app:")));
            continue;
        }
        static const QStringList everywhere = {QStringLiteral("notebook:toggle"), QStringLiteral("notebook:import")};
        if (id.startsWith(QLatin1String("notebook:")) && !everywhere.contains(id)) {
            // Réécriture : une requête à l'IA, une proposition à la fois.
            const bool busy = (id == QLatin1String("notebook:ai-rewrite") || id == QLatin1String("notebook:ai-draft"))
                              && (m_ai->isBusy() || (m_notebook && m_notebook->isRewriting()));
            m_commands->action(id)->setEnabled(notebook && !busy);
            continue;
        }
        const bool codeOnly = single.contains(id)
            || std::any_of(families.cbegin(), families.cend(), [&id](const QString &f) { return id.startsWith(f); });
        if (!codeOnly) {
            m_commands->action(id)->setEnabled(true);
            continue;
        }
        // Une requête à l'IA à la fois : commandes grisées pendant qu'elle court.
        const bool busy = id.startsWith(QLatin1String("ai:")) && m_ai->isBusy();
        m_commands->action(id)->setEnabled(!notebook && !busy);
    }
}

void MainWindow::connectNotebook()
{
    m_notebookClaim->setYielder([this] { return yieldNotebook(); });
    connect(m_notebookClaim, &NotebookClaim::granted, this, &MainWindow::createNotebook);
    connect(m_notebookClaim, &NotebookClaim::refused, this, &MainWindow::notebookRefused);
    connect(m_transfer, &NotebookTransfer::message, this, [this](const QString &text) { flash(text, MessageTime::Long); });
    connect(m_transfer, &NotebookTransfer::errorOccurred, this, &MainWindow::showError);
    m_notebookBar->setText(tr("Ce dossier est celui du cahier."));
    m_notebookBar->primaryButton()->setText(tr("Passer en mode cahier"));
    m_notebookBar->secondaryButton()->setText(tr("Ouvrir ici quand même"));
    connect(m_notebookBar->primaryButton(), &QPushButton::clicked, this, [this] {
        m_notebookBar->hide();
        toggleNotebook();
    });
    connect(m_notebookBar->secondaryButton(), &QPushButton::clicked, this, [this] {
        m_allowedNotebook = m_offeredNotebook;
        openProject(m_allowedNotebook);
    });
}

void MainWindow::offerNotebook(const QString &dir)
{
    m_offeredNotebook = dir;
    m_notebookBar->show();
}
