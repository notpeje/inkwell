#include "app/MainWindow.h"

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"

#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/LineOps.h"
#include "editor/MultiCursor.h"
#include "project/FileTree.h"
#include "ui/MemoryIndicator.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenuBar>
#include <QMessageBox>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>

MainWindow::MainWindow(const QString &configPath, QWidget *parent)
    : QMainWindow(parent)
    , m_config(new Config(configPath.isEmpty() ? Config::defaultPath() : configPath, this))
    , m_commands(new CommandRegistry(this))
    , m_keymap(new KeymapManager(m_commands, this))
    , m_splitter(new QSplitter(Qt::Horizontal, this))
    , m_fileTree(new FileTree(m_splitter))
    , m_tabs(new EditorTabs(m_splitter))
{
    m_splitter->addWidget(m_fileTree);
    m_splitter->addWidget(m_tabs);
    m_splitter->setStretchFactor(0, 0);   // l'arbre garde sa largeur
    m_splitter->setStretchFactor(1, 1);   // les éditeurs prennent la place restante
    m_splitter->setSizes({250, 950});
    m_splitter->setChildrenCollapsible(false);
    setCentralWidget(m_splitter);

    m_fileTree->hide();   // visible seulement quand un projet est ouvert
    connect(m_fileTree, &FileTree::fileActivated, this, &MainWindow::openFile);
    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &MainWindow::updateTitle);
    connect(m_tabs, &EditorTabs::errorOccurred, this, &MainWindow::showError);
    connect(m_tabs, &EditorTabs::fileSaved, this, &MainWindow::onFileSaved);
    connect(m_config, &Config::changed, this, &MainWindow::applyConfig);
    connect(m_keymap, &KeymapManager::shortcutsApplied, this,
            [this] { m_tabs->setReservedKeys(m_keymap->allShortcuts()); });

    registerCommands();
    buildMenus();
    m_keymapWarnings = m_keymap->apply();   // défauts, même si config.json est illisible
    m_config->setKeymapHelp(m_keymap->configHelp());
    // Empreinte mémoire, discrète, à droite de la barre d'état.
    statusBar()->addPermanentWidget(new MemoryIndicator(statusBar()));
    statusBar()->setSizeGripEnabled(false);
    statusBar()->showMessage(tr("Prêt"), 2000);
    reloadConfig();
    resize(1200, 800);
    updateTitle();
}

const QList<std::pair<QString, QStringList>> &MainWindow::menuLayout()
{
    static const QList<std::pair<QString, QStringList>> layout = {
        {tr("&Fichier"),
         {QStringLiteral("application:new-file"), QStringLiteral("application:open-file"),
          QStringLiteral("application:open-folder"), QStringLiteral("-"), QStringLiteral("core:save"),
          QStringLiteral("core:save-as"), QStringLiteral("core:close"), QStringLiteral("-"),
          QStringLiteral("application:quit")}},
        {tr("É&dition"),
         {QStringLiteral("core:undo"), QStringLiteral("core:redo"), QStringLiteral("-"),
          QStringLiteral("core:cut"), QStringLiteral("core:copy"), QStringLiteral("core:paste"),
          QStringLiteral("-"), QStringLiteral("core:select-all"), QStringLiteral("-"),
          QStringLiteral("editor:toggle-line-comments"), QStringLiteral("-"), QStringLiteral("editor:move-line-up"),
          QStringLiteral("editor:move-line-down"), QStringLiteral("editor:duplicate-lines"),
          QStringLiteral("editor:delete-line"), QStringLiteral("editor:join-lines")}},
        {tr("&Sélection"),
         {QStringLiteral("find-and-replace:select-next"), QStringLiteral("find-and-replace:select-all"),
          QStringLiteral("find-and-replace:select-skip"), QStringLiteral("find-and-replace:select-undo"),
          QStringLiteral("-"), QStringLiteral("editor:add-selection-above"),
          QStringLiteral("editor:add-selection-below"), QStringLiteral("editor:select-line"), QStringLiteral("-"),
          QStringLiteral("editor:consolidate-selections")}},
        {tr("&Affichage"),
         {QStringLiteral("tree-view:toggle"), QStringLiteral("-"), QStringLiteral("pane:show-next-item"),
          QStringLiteral("pane:show-previous-item"), QStringLiteral("pane:show-next-recently-used-item"),
          QStringLiteral("pane:show-previous-recently-used-item")}},
    };
    return layout;
}

void MainWindow::withEditor(const std::function<void(EditorTab *)> &fn)
{
    if (EditorTab *editor = m_tabs->currentEditor())
        fn(editor);
}

void MainWindow::registerCommands()
{
    // Identifiants repris d'Atom/Pulsar ; raccourcis dans KeymapManager::defaultBindings.
    CommandRegistry *c = m_commands;
    c->add(QStringLiteral("application:new-file"), tr("Nouveau fichier"), [this] { m_tabs->newFile(); });
    c->add(QStringLiteral("application:open-file"), tr("Ouvrir un fichier…"), [this] { chooseFile(); });
    c->add(QStringLiteral("application:open-folder"), tr("Ouvrir un dossier…"), [this] { chooseProject(); });
    c->add(QStringLiteral("core:save"), tr("Enregistrer"), [this] { m_tabs->save(m_tabs->currentEditor()); });
    c->add(QStringLiteral("core:save-as"), tr("Enregistrer sous…"),
           [this] { m_tabs->saveAs(m_tabs->currentEditor()); });
    c->add(QStringLiteral("core:close"), tr("Fermer l'onglet"), [this] { m_tabs->closeCurrentTab(); });
    c->add(QStringLiteral("application:quit"), tr("Quitter"), [this] { close(); });

    c->add(QStringLiteral("core:undo"), tr("Annuler"), [this] { withEditor([](EditorTab *e) { e->undo(); }); });
    c->add(QStringLiteral("core:redo"), tr("Rétablir"), [this] { withEditor([](EditorTab *e) { e->redo(); }); });
    // Couper / copier / coller passent par le multi-curseur : une ligne par sélection.
    c->add(QStringLiteral("core:cut"), tr("Couper"),
           [this] { withEditor([](EditorTab *e) { e->multiCursor()->cut(); }); });
    c->add(QStringLiteral("core:copy"), tr("Copier"),
           [this] { withEditor([](EditorTab *e) { e->multiCursor()->copy(); }); });
    c->add(QStringLiteral("core:paste"), tr("Coller"),
           [this] { withEditor([](EditorTab *e) { e->multiCursor()->paste(); }); });
    c->add(QStringLiteral("core:select-all"), tr("Tout sélectionner"),
           [this] { withEditor([](EditorTab *e) { e->selectAll(); }); });

    // Lignes (toutes les sélections à la fois).
    auto lines = [this, c](const char *id, const QString &title, std::function<void(EditorTab *)> fn) {
        c->add(QLatin1String(id), title, [this, fn] { withEditor(fn); });
    };
    lines("editor:toggle-line-comments", tr("Commenter / décommenter"),
          [](EditorTab *e) { LineOps::toggleComments(e, e->commentSyntax()); });
    lines("editor:move-line-up", tr("Monter la ligne"), [](EditorTab *e) { LineOps::moveLines(e, -1); });
    lines("editor:move-line-down", tr("Descendre la ligne"), [](EditorTab *e) { LineOps::moveLines(e, 1); });
    lines("editor:duplicate-lines", tr("Dupliquer la ligne"), [](EditorTab *e) { LineOps::duplicateLines(e); });
    lines("editor:delete-line", tr("Supprimer la ligne"), [](EditorTab *e) { LineOps::deleteLines(e); });
    lines("editor:join-lines", tr("Joindre les lignes"), [](EditorTab *e) { LineOps::joinLines(e); });

    // Multi-curseur.
    lines("find-and-replace:select-next", tr("Sélectionner l'occurrence suivante"),
          [](EditorTab *e) { e->multiCursor()->selectNext(); });
    lines("find-and-replace:select-all", tr("Sélectionner toutes les occurrences"),
          [](EditorTab *e) { e->multiCursor()->selectAll(); });
    lines("find-and-replace:select-skip", tr("Passer cette occurrence"),
          [](EditorTab *e) { e->multiCursor()->skipNext(); });
    lines("find-and-replace:select-undo", tr("Annuler la dernière sélection"),
          [](EditorTab *e) { e->multiCursor()->undoSelection(); });
    lines("editor:add-selection-above", tr("Ajouter un curseur au-dessus"),
          [](EditorTab *e) { e->multiCursor()->addSelectionAbove(); });
    lines("editor:add-selection-below", tr("Ajouter un curseur en dessous"),
          [](EditorTab *e) { e->multiCursor()->addSelectionBelow(); });
    lines("editor:select-line", tr("Sélectionner la ligne"), [](EditorTab *e) { LineOps::selectLines(e); });
    lines("editor:consolidate-selections", tr("Une seule sélection"),
          [](EditorTab *e) { e->multiCursor()->consolidate(); });

    c->add(QStringLiteral("tree-view:toggle"), tr("Afficher/masquer l'arborescence"), [this] { toggleFileTree(); });
    c->add(QStringLiteral("pane:show-next-item"), tr("Onglet suivant"), [this] { m_tabs->showNextTab(); });
    c->add(QStringLiteral("pane:show-previous-item"), tr("Onglet précédent"), [this] { m_tabs->showPreviousTab(); });
    c->add(QStringLiteral("pane:show-next-recently-used-item"), tr("Onglet utilisé avant"),
           [this] { m_tabs->showNextRecentTab(); });
    c->add(QStringLiteral("pane:show-previous-recently-used-item"), tr("Onglet utilisé après"),
           [this] { m_tabs->showPreviousRecentTab(); });

    // Les raccourcis marchent aussi pour une commande absente des menus.
    addActions(c->actions());
}

void MainWindow::buildMenus()
{
    for (const auto &[title, ids] : menuLayout())
        m_commands->fillMenu(menuBar()->addMenu(title), ids);
}

void MainWindow::openProject(const QString &dir)
{
    m_projectDir = QDir(dir).absolutePath();
    m_fileTree->setRootPath(m_projectDir);
    m_fileTree->show();
    m_tabs->setDefaultDir(m_projectDir);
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

void MainWindow::toggleFileTree()
{
    m_fileTree->setVisible(!m_fileTree->isVisible());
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

void MainWindow::showError(const QString &title, const QString &message)
{
    QMessageBox::warning(this, title, message);
}

void MainWindow::updateTitle()
{
    EditorTab *editor = m_tabs->currentEditor();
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
        statusBar()->showMessage(tr("Configuration non créée : %1").arg(error), 10000);
    // JSON invalide : les réglages en place sont gardés, l'erreur est signalée sans bloquer.
    if (!m_config->load()) {
        statusBar()->showMessage(tr("Configuration ignorée : %1").arg(m_config->lastError()), 10000);
        return;
    }
    // applyConfig (signal changed) a déjà posé les raccourcis : leurs avertissements suivent.
    const QStringList warnings = m_config->warnings() + m_keymapWarnings;
    if (!warnings.isEmpty())
        statusBar()->showMessage(tr("Configuration : %1").arg(warnings.join(QStringLiteral(" ; "))), 10000);
}

void MainWindow::applyConfig()
{
    const Theme theme = Theme::byName(m_config->themeName());
    QApplication::setPalette(theme.isDark ? theme.applicationPalette()
                                          : QApplication::style()->standardPalette());
    m_tabs->applySettings(m_config->editor(), theme);
    m_keymapWarnings = m_keymap->apply(m_config->keymap());
}

void MainWindow::onFileSaved(const QString &path)
{
    if (path == EditorTab::normalizedPath(m_config->path()))
        reloadConfig();
}
