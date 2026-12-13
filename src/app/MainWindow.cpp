#include "app/MainWindow.h"

#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "project/FileTree.h"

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

    createActions();
    statusBar()->showMessage(tr("Prêt"), 2000);
    reloadConfig();
    resize(1200, 800);
    updateTitle();
}

void MainWindow::createActions()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("&Fichier"));

    QAction *newAct = fileMenu->addAction(tr("Nouveau fichier"));
    newAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    connect(newAct, &QAction::triggered, m_tabs, &EditorTabs::newFile);

    QAction *openFileAct = fileMenu->addAction(tr("Ouvrir un fichier…"));
    openFileAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
    connect(openFileAct, &QAction::triggered, this, &MainWindow::chooseFile);

    QAction *openDirAct = fileMenu->addAction(tr("Ouvrir un dossier…"));
    openDirAct->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));
    connect(openDirAct, &QAction::triggered, this, &MainWindow::chooseProject);

    fileMenu->addSeparator();
    QAction *saveAct = fileMenu->addAction(tr("Enregistrer"));
    saveAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
    connect(saveAct, &QAction::triggered, this, [this] { m_tabs->save(m_tabs->currentEditor()); });

    QAction *saveAsAct = fileMenu->addAction(tr("Enregistrer sous…"));
    saveAsAct->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    connect(saveAsAct, &QAction::triggered, this, [this] { m_tabs->saveAs(m_tabs->currentEditor()); });

    QAction *closeAct = fileMenu->addAction(tr("Fermer l'onglet"));
    closeAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_W));
    connect(closeAct, &QAction::triggered, m_tabs, &EditorTabs::closeCurrentTab);


    fileMenu->addSeparator();
    QAction *quitAct = fileMenu->addAction(tr("Quitter"));
    quitAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
    connect(quitAct, &QAction::triggered, this, &QWidget::close);

    QMenu *viewMenu = menuBar()->addMenu(tr("&Affichage"));
    QAction *toggleTreeAct = viewMenu->addAction(tr("Afficher/masquer l'arborescence"));
    toggleTreeAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Backslash));
    connect(toggleTreeAct, &QAction::triggered, this, &MainWindow::toggleFileTree);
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
    if (!m_config->warnings().isEmpty())
        statusBar()->showMessage(tr("Configuration : %1").arg(m_config->warnings().join(QStringLiteral(" ; "))),
                                 10000);
}

void MainWindow::applyConfig()
{
    const Theme theme = Theme::byName(m_config->themeName());
    QApplication::setPalette(theme.isDark ? theme.applicationPalette()
                                          : QApplication::style()->standardPalette());
    m_tabs->applySettings(m_config->editor(), theme);
}

void MainWindow::onFileSaved(const QString &path)
{
    if (path == EditorTab::normalizedPath(m_config->path()))
        reloadConfig();
}
