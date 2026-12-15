#include "app/MainWindow.h"

#include "ai/AiClient.h"
#include "ai/AiCommenter.h"
#include "ai/AiReviewer.h"
#include "app/CommandRegistry.h"
#include "app/FileSyncController.h"
#include "app/KeymapManager.h"
#include "app/SearchController.h"

#include "config/Config.h"
#include "editor/Autocomplete.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/LineOps.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetLibrary.h"
#include "git/GitRepository.h"
#include "project/FileTree.h"
#include "project/FileWatcher.h"
#include "project/ProjectIndex.h"
#include "terminal/TerminalPanel.h"
#include "ui/CommandPalette.h"
#include "ui/FileFinder.h"
#include "ui/LanguageSelector.h"
#include "ui/DiskChangeBar.h"
#include "ui/EditorStatus.h"
#include "ui/AiIndicator.h"
#include "ui/AiResultView.h"
#include "ui/BranchSelector.h"
#include "ui/GitBranchIndicator.h"
#include "ui/GitGraphView.h"
#include "ui/FindBar.h"
#include "ui/MailView.h"
#include "ui/MailIndicator.h"
#include "ui/MemoryIndicator.h"
#include "ui/MenuButton.h"
#include "ui/RoundedPanel.h"
#include "ui/ToolTip.h"
#include "ui/SearchResultsView.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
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
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

MainWindow::MainWindow(const QString &configPath, QWidget *parent)
    : QMainWindow(parent)
    , m_config(new Config(configPath.isEmpty() ? Config::defaultPath() : configPath, this))
    , m_commands(new CommandRegistry(this))
    , m_keymap(new KeymapManager(m_commands, this))
    , m_splitter(new QSplitter(Qt::Horizontal, this))
    , m_mainMenu(std::make_unique<QMenu>())
    , m_treePanel(new QWidget(m_splitter))
    , m_fileTree(new FileTree(m_treePanel))
    , m_vSplitter(new QSplitter(Qt::Vertical, m_splitter))
    , m_editorArea(new QWidget(m_vSplitter))
    , m_editorSplitter(new QSplitter(Qt::Horizontal, m_editorArea))
    , m_tabs(new EditorTabs(m_editorSplitter))
    , m_results(new SearchResultsView(m_editorSplitter))
    , m_findBar(new FindBar(m_editorArea))
    , m_search(new SearchController(m_findBar, m_results, m_tabs, this))
    , m_diskBar(new DiskChangeBar(m_editorArea))
    , m_fileSync(new FileSyncController(m_tabs, m_diskBar, this))
    , m_index(new ProjectIndex(this))
    , m_editorStatus(new EditorStatus(statusBar(), this))
    , m_gitIndicator(new GitBranchIndicator(statusBar()))
    , m_ai(new AiClient(this))
    , m_aiIndicator(new AiIndicator(m_ai, statusBar()))
    , m_mailIndicator(new MailIndicator(statusBar()))
    , m_snippets(std::make_unique<SnippetLibrary>(SnippetLibrary::pathNextTo(m_config->path())))
    , m_settingsWatcher(new FileWatcher(this))
{
    m_tabs->setSnippetLibrary(m_snippets.get());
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
    m_vSplitter->addWidget(m_editorArea);
    m_vSplitter->setChildrenCollapsible(false);
    m_splitter->addWidget(m_vSplitter);
    m_splitter->setStretchFactor(0, 0);   // l'arbre garde sa largeur
    m_splitter->setStretchFactor(1, 1);   // les éditeurs prennent la place restante
    m_splitter->setSizes({250, 950});
    m_splitter->setChildrenCollapsible(false);
    // Panneaux flottants, séparés par le fond de la fenêtre.
    for (QSplitter *splitter : {m_splitter, m_vSplitter, m_editorSplitter})
        splitter->setHandleWidth(RoundedPanel::Gap);
    m_splitter->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, RoundedPanel::Gap, 0);
    RoundedPanel::install(m_treePanel);
    RoundedPanel::install(m_tabs, QPalette::AlternateBase);   // fond de l'éditeur
    RoundedPanel::install(m_results);
    RoundedPanel::install(m_findBar);
    RoundedPanel::install(m_diskBar, QPalette::NoRole);
    setCentralWidget(m_splitter);

    // Arbre caché (aucun projet, ctrl-\\) : le bouton ☰ passe à gauche des onglets.
    m_tabsMenuButton = new MenuButton(m_mainMenu.get(), m_tabs);
    setTreeVisible(false);
    qApp->installEventFilter(this);
    connect(m_fileTree, &FileTree::fileActivated, this, &MainWindow::openFile);
    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &MainWindow::updateTitle);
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
    connect(m_tabs, &EditorTabs::errorOccurred, this, &MainWindow::showError);
    connect(m_fileSync, &FileSyncController::errorOccurred, this, &MainWindow::showError);
    connect(m_fileSync, &FileSyncController::message, this, [this](const QString &text) { flash(text, MessageTime::Normal); });
    connect(m_tabs, &EditorTabs::fileSaved, this, &MainWindow::onFileSaved);
    connect(m_config, &Config::changed, this, &MainWindow::applyConfig);
    connect(m_keymap, &KeymapManager::shortcutsApplied, this, [this] {
        m_tabs->setReservedKeys(m_keymap->allShortcuts());
        applyTerminalSettings();
    });

    registerCommands();
    buildMenus();
    m_keymapWarnings = m_keymap->apply();   // défauts, même si config.json est illisible
    m_config->setKeymapHelp(m_keymap->configHelp());
    // Barre d'état : éditeur courant (EditorStatus), puis IA, mails, branche Git et mémoire à droite.
    statusBar()->setContentsMargins(RoundedPanel::Gap, 3, RoundedPanel::Gap, 3);
    statusBar()->addPermanentWidget(m_aiIndicator);
    statusBar()->addPermanentWidget(m_mailIndicator);
    connect(m_mailIndicator, &StatusItem::clicked, this, &MainWindow::toggleMail);
    statusBar()->addPermanentWidget(m_gitIndicator);
    statusBar()->addPermanentWidget(new MemoryIndicator(statusBar()));
    connect(m_tabs, &EditorTabs::currentEditorChanged, m_editorStatus, &EditorStatus::setEditor);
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
          QStringLiteral("editor:consolidate-selections")}},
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
         {QStringLiteral("command-palette:toggle"), QStringLiteral("grammar-selector:show"), QStringLiteral("-"),
          QStringLiteral("tree-view:toggle"), QStringLiteral("terminal:toggle"), QStringLiteral("terminal:focus"),
          QStringLiteral("git:graph"), QStringLiteral("git:switch-branch"),
          QStringLiteral("mail:toggle"),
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
    if (EditorTab *editor = m_tabs->currentEditor())
        fn(editor);
}

void MainWindow::addEditorCommand(const QString &id, const QString &title, std::function<void(EditorTab *)> fn)
{
    m_commands->add(id, title, [this, fn = std::move(fn)] { withEditor(fn); });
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
}

void MainWindow::registerFileCommands()
{
    CommandRegistry *c = m_commands;
    c->add(QStringLiteral("application:new-file"), tr("Nouveau fichier"), [this] { m_tabs->newFile(); });
    c->add(QStringLiteral("application:open-file"), tr("Ouvrir un fichier…"), [this] { chooseFile(); });
    c->add(QStringLiteral("application:open-folder"), tr("Ouvrir un dossier…"), [this] { chooseProject(); });
    c->add(QStringLiteral("core:save"), tr("Enregistrer"), [this] { m_tabs->save(m_tabs->currentEditor()); });
    c->add(QStringLiteral("core:save-as"), tr("Enregistrer sous…"),
           [this] { m_tabs->saveAs(m_tabs->currentEditor()); });
    c->add(QStringLiteral("core:close"), tr("Fermer l'onglet"), [this] { m_tabs->closeCurrentTab(); });
    c->add(QStringLiteral("application:quit"), tr("Quitter"), [this] { close(); });
    // Recherche floue.
    c->add(QStringLiteral("fuzzy-finder:toggle-file-finder"), tr("Trouver un fichier…"),
           [this] { showFileFinder(false); });
    c->add(QStringLiteral("fuzzy-finder:toggle-buffer-finder"), tr("Trouver un onglet ouvert…"),
           [this] { showFileFinder(true); });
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
        else
            withEditor([](EditorTab *e) { e->multiCursor()->copy(); });
    });
    c->add(QStringLiteral("core:paste"), tr("Coller"), [this] {
        if (m_terminal && m_terminal->hasTerminalFocus())
            m_terminal->paste();
        else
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
    // Échap : ferme d'abord la barre de recherche, puis réduit les sélections.
    m_commands->add(QStringLiteral("editor:consolidate-selections"), tr("Une seule sélection"), [this] {
        if (!m_findBar->isHidden())
            m_findBar->closeBar();
        else
            withEditor([](EditorTab *e) { e->multiCursor()->consolidate(); });
    });
}

void MainWindow::registerFindCommands()
{
    // Rechercher / remplacer (FindBar), identifiants du paquet find-and-replace de Pulsar.
    CommandRegistry *c = m_commands;
    FindBar *f = m_findBar;
    auto find = [c](const char *id, const QString &title, std::function<void()> fn) {
        c->add(QLatin1String(id), title, std::move(fn));
    };
    find("find-and-replace:show", tr("Rechercher…"), [f] { f->showFind(); });
    find("find-and-replace:show-replace", tr("Remplacer…"), [f] { f->showReplace(); });
    find("find-and-replace:find-next", tr("Occurrence suivante"), [f] { f->findNext(); });
    find("find-and-replace:find-previous", tr("Occurrence précédente"), [f] { f->findPrevious(); });
    find("find-and-replace:find-next-selected", tr("Chercher la sélection, vers le bas"),
         [f] { f->findNextSelected(); });
    find("find-and-replace:find-previous-selected", tr("Chercher la sélection, vers le haut"),
         [f] { f->findPreviousSelected(); });
    find("find-and-replace:use-selection-as-find-pattern", tr("Sélection comme motif"),
         [f] { f->useSelectionAsFindPattern(); });
    find("find-and-replace:use-selection-as-replace-pattern", tr("Sélection comme remplacement"),
         [f] { f->useSelectionAsReplacePattern(); });
    find("find-and-replace:replace-next", tr("Remplacer et passer au suivant"), [f] { f->replaceNext(); });
    find("find-and-replace:replace-all", tr("Tout remplacer"), [this, f] {
        if (f->scope() == FindBar::Scope::Folder)
            m_search->replaceInFolder();
        else
            f->replaceAll();
    });
    find("find-and-replace:find-all", tr("Sélectionner toutes les occurrences trouvées"),
         [f] { f->selectAllMatches(); });
    find("find-and-replace:toggle-case-option", tr("Option : respecter la casse"), [f] { f->toggleCaseSensitive(); });
    find("find-and-replace:toggle-whole-word-option", tr("Option : mot entier"), [f] { f->toggleWholeWord(); });
    find("project-find:show", tr("Rechercher dans le projet…"), [this] { findInProject(); });
    find("find-and-replace:toggle-regex-option", tr("Option : expression régulière"), [f] { f->toggleRegex(); });

}

void MainWindow::registerViewCommands()
{
    CommandRegistry *c = m_commands;
    c->add(QStringLiteral("tree-view:toggle"), tr("Afficher/masquer l'arborescence"), [this] { toggleFileTree(); });
    c->add(QStringLiteral("terminal:toggle"), tr("Afficher/masquer le terminal"), [this] { toggleTerminal(); });
    c->add(QStringLiteral("terminal:focus"), tr("Aller au terminal / à l'éditeur"), [this] { toggleTerminalFocus(); });
    c->add(QStringLiteral("git:graph"), tr("Afficher/masquer le graphe Git"), [this] { toggleGitGraph(); });
    c->add(QStringLiteral("git:switch-branch"), tr("Changer de branche…"), [this] { toggleBranchSelector(); });
    c->add(QStringLiteral("mail:toggle"), tr("Afficher/masquer les mails"), [this] { toggleMail(); });
    c->add(QLatin1String(CommandPalette::ToggleId), tr("Palette de commandes…"), [this] { toggleCommandPalette(); });
    c->add(QStringLiteral("grammar-selector:show"), tr("Choisir le langage…"), [this] { toggleLanguageSelector(); });
    c->add(QStringLiteral("pane:show-next-item"), tr("Onglet suivant"), [this] { m_tabs->showNextTab(); });
    c->add(QStringLiteral("pane:show-previous-item"), tr("Onglet précédent"), [this] { m_tabs->showPreviousTab(); });
    c->add(QStringLiteral("pane:show-next-recently-used-item"), tr("Onglet utilisé avant"),
           [this] { m_tabs->showNextRecentTab(); });
    c->add(QStringLiteral("pane:show-previous-recently-used-item"), tr("Onglet utilisé après"),
           [this] { m_tabs->showPreviousRecentTab(); });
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
    connect(m_ai, &AiClient::busyChanged, this, [actions](bool busy) {
        for (QAction *action : actions)
            action->setEnabled(!busy);
    });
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
    m_projectDir = QDir(dir).absolutePath();
    m_fileTree->setRootPath(m_projectDir);
    setTreeVisible(true);
    m_projectName->setText(QFileInfo(m_projectDir).fileName());
    m_projectName->setToolTip(ToolTip::plain(m_projectDir));
    m_tabs->setDefaultDir(m_projectDir);
    m_index->setRoot(m_projectDir);   // parcouru au premier ctrl-p
    m_editorStatus->setProjectDir(m_projectDir);
    // Dépôt Git cherché une fois la fenêtre affichée (git lancé hors du démarrage).
    if (!m_git) {
        m_git = new GitRepository(this);
        m_gitIndicator->setRepository(m_git);
        m_fileTree->setGitRepository(m_git);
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

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_tabs->confirmCloseAll())
        event->accept();
    else
        event->ignore();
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
    setTreeVisible(m_treePanel->isHidden());
}

void MainWindow::setTreeVisible(bool visible)
{
    m_treePanel->setVisible(visible);
    m_tabs->setLeadingWidget(visible ? nullptr : m_tabsMenuButton);
}

MenuButton *MainWindow::menuButton() const
{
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
    m_terminal = new TerminalPanel(m_vSplitter);
    RoundedPanel::install(m_terminal, QPalette::NoRole);   // QTermWidget peint son fond
    m_vSplitter->addWidget(m_terminal);
    m_vSplitter->setStretchFactor(0, 2);
    m_vSplitter->setStretchFactor(1, 1);
    m_terminal->hide();
    applyTerminalSettings();
    // exit ou ctrl-d : le panneau se ferme, le prochain ctrl-` relance un shell.
    connect(m_terminal, &TerminalPanel::shellFinished, this, [this] {
        const bool hadFocus = m_terminal->isAncestorOf(QApplication::focusWidget());
        m_terminal->hide();
        if (hadFocus || !QApplication::focusWidget())
            focusEditor();
    });
    // Un tiers de la hauteur à la première ouverture ; ensuite le séparateur garde sa place.
    const int height = m_vSplitter->height();
    m_vSplitter->setSizes({height - height / 3, height / 3});
    return m_terminal;
}

void MainWindow::applyTerminalSettings()
{
    if (!m_terminal)
        return;
    m_terminal->applySettings(m_config->terminal(), m_config->editor(),
                              Theme::byName(m_config->themeName()));
    m_terminal->setReservedKeys(m_keymap->shortcuts(QStringLiteral("terminal:toggle"))
                                + m_keymap->shortcuts(QStringLiteral("terminal:focus")));
}

void MainWindow::sizeSidePage(QWidget *page)
{
    // Tailles données pour chaque page du séparateur (les cachées comptent aussi).
    const int width = m_editorSplitter->width();
    QList<int> sizes(m_editorSplitter->count(), 0);
    sizes[0] = width * 3 / 5;
    sizes[m_editorSplitter->indexOf(page)] = width - width * 3 / 5;
    m_editorSplitter->setSizes(sizes);
}

void MainWindow::hideSidePages(const QWidget *keep)
{
    bool hadFocus = false;
    for (QWidget *page : std::initializer_list<QWidget *>{m_results, m_gitGraph, m_aiResult, m_mail}) {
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

MailView *MainWindow::ensureMailView()
{
    if (m_mail)
        return m_mail;
    m_mail = new MailView(m_editorSplitter);
    RoundedPanel::install(m_mail);
    m_mailIndicator->setClient(m_mail->client());
    m_editorSplitter->addWidget(m_mail);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_mail), 2);
    m_mail->hide();
    m_mail->setTheme(Theme::byName(m_config->themeName()));
    connect(m_mail, &MailView::closeRequested, this, &MainWindow::closeMail);
    return m_mail;
}

void MainWindow::toggleMail()
{
    if (m_mail && m_mail->isVisible()) {
        closeMail();
        return;
    }
    if (!m_config->mail().isConfigured()) {
        flash(tr("Mails non configurés : section « mail » de config.json (host, user, password)"), MessageTime::Long);
        return;
    }
    MailView *page = ensureMailView();
    page->setSettings(m_config->mail());
    hideSidePages(page);
    page->show();
    sizeSidePage(page);
    page->open();
    page->focusList();
}

void MainWindow::closeMail()
{
    if (!m_mail)
        return;
    const bool hadFocus = m_mail->isAncestorOf(QApplication::focusWidget());
    m_mail->hide();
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
    if (!terminal->isRunning()) {
        const QString dir = currentFolder();
        terminal->start(dir.isEmpty() ? QDir::homePath() : dir);
    }
    terminal->show();
    terminal->focusTerminal();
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
    if (EditorTab *editor = m_tabs->currentEditor())
        editor->setFocus(Qt::ShortcutFocusReason);
    else
        m_tabs->setFocus(Qt::ShortcutFocusReason);
}

void MainWindow::chooseProject()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Ouvrir un dossier"), m_projectDir);
    if (!dir.isEmpty())
        openProject(dir);
}

void MainWindow::chooseFile()
{
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Ouvrir des fichiers"), m_projectDir);
    for (const QString &f : files)
        openFile(f);
}

void MainWindow::findInProject()
{
    const QString dir = currentFolder();
    m_search->searchInFolder(dir.isEmpty() ? QDir::currentPath() : dir);
}

void MainWindow::showFileFinder(bool openFilesOnly)
{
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
    EditorTab *editor = m_tabs->currentEditor();
    if (!editor && !(m_languageSelector && m_languageSelector->isOpen()))
        return;
    if (!m_languageSelector)
        m_languageSelector = new LanguageSelector(this);
    dismissPopupsExcept(m_languageSelector);
    m_languageSelector->toggle(editor);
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
                              static_cast<FuzzyPopup *>(m_branchSelector)}) {
        if (popup && popup != keep && popup->isOpen())
            popup->dismiss();
    }
}

void MainWindow::showError(const QString &title, const QString &message)
{
    QMessageBox::warning(this, title, message);
}

void MainWindow::updateTitle()
{
    EditorTab *editor = m_tabs->currentEditor();
    m_fileTree->setCurrentFile(editor && !editor->isUntitled() ? editor->filePath() : QString());
    QStringList parts;
    if (editor)
        parts << editor->displayName() + QStringLiteral("[*]");   // [*] : marque « modifié »
    if (!m_projectDir.isEmpty())
        parts << QFileInfo(m_projectDir).fileName();
    setWindowModified(editor && editor->isModified());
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

void MainWindow::applyConfig()
{
    const Theme theme = Theme::byName(m_config->themeName());
    QApplication::setPalette(theme.applicationPalette());
    m_tabs->applySettings(m_config->editor(), theme);
    m_findBar->setTheme(theme);
    m_results->setTheme(theme);
    m_fileTree->setTheme(theme);
    if (m_gitGraph)
        m_gitGraph->setTheme(theme);
    if (m_aiResult)
        m_aiResult->setTheme(theme);
    if (m_mail) {
        m_mail->setTheme(theme);
        m_mail->setSettings(m_config->mail());   // compte changé : reconnexion si visible
    }
    m_keymapWarnings = m_keymap->apply(m_config->keymap());   // puis applyTerminalSettings
    m_aiIndicator->setSettings(m_config->ai());
    m_mailIndicator->setSettings(m_config->mail());
}

void MainWindow::onFileSaved(const QString &path)
{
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
