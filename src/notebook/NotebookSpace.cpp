#include "notebook/NotebookSpace.h"

#include "app/BackupStore.h"
#include "app/FileActions.h"
#include "app/FileSyncController.h"
#include "app/RecoveryOffer.h"
#include "app/SearchController.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "draw/DrawPage.h"
#include "notebook/DrawingTab.h"
#include "notebook/NewNoteDialog.h"
#include "notebook/NoteSaver.h"
#include "project/FileTree.h"
#include "project/ProjectIndex.h"
#include "ui/DiskChangeBar.h"
#include "ui/FileFinder.h"
#include "ui/FindBar.h"
#include "ui/MarkdownView.h"
#include "ui/MenuButton.h"
#include "ui/NoticeBar.h"
#include "ui/RoundedPanel.h"
#include "ui/SearchResultsView.h"
#include "ui/ToolTip.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSplitter>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

QString NotebookSpace::stateDir(const QString &dir)
{
    return QDir(dir).filePath(QStringLiteral(".inkwell"));
}

NotebookSpace::NotebookSpace(const QString &dir, QMenu *menu, QWidget *parent)
    : QWidget(parent)
    , m_dir(dir)
    , m_splitter(new QSplitter(Qt::Horizontal, this))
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
    , m_saver(new NoteSaver(m_tabs, m_fileSync->watcher(), this))
    , m_backups(new BackupStore(stateDir(dir), m_tabs, this))
    , m_index(new ProjectIndex(this))
    , m_fileActions(new FileActions(m_tabs, this))
    , m_sessionTimer(new QTimer(this))
    , m_sessions(stateDir(dir))
    , m_templates(dir)
    , m_theme(Theme::byName(QStringLiteral("cahier")))
{
    buildLayout(menu);
    connectParts();
    m_fileTree->setHiddenFilesShown(false);
    m_fileTree->setDrawingsOffered(true);
    // Un remplacement dans leur JSON les abîmerait.
    m_search->setSkippedSuffixes({DrawingTab::suffix()});
    m_fileTree->setRootPath(m_dir);
    m_askNote = [this](const QStringList &templates) -> NewNote {
        NewNoteDialog dialog(templates, this);
        if (dialog.exec() != QDialog::Accepted)
            return {};
        return {dialog.name(), dialog.templateName()};
    };
    m_tabs->setDefaultDir(m_dir);
    m_tabs->setAutoSaved(true);
    m_index->setRoot(m_dir);   // parcouru au premier ctrl-p
}

NotebookSpace::~NotebookSpace()
{
    delete m_finder;   // suit m_tabs et m_index, sans être notre enfant
}

FileFinder *NotebookSpace::finder() const
{
    return m_finder;
}

void NotebookSpace::setGuard(std::function<bool()> guard)
{
    m_guard = guard;
    m_saver->setGuard(std::move(guard));
}

void NotebookSpace::abandon()
{
    m_sessionActive = false;
    for (EditorTab *editor : m_tabs->editors())
        if (DrawingTab *drawing = DrawingTab::of(editor))
            drawing->sync();
    m_backups->flush();
    // Avant les onglets, dont la fermeture efface les copies. Dossier rendu : proposé à la
    // prochaine ouverture du cahier.
    delete std::exchange(m_backups, nullptr);
}

void NotebookSpace::buildLayout(QMenu *menu)
{
    m_editorSplitter->addWidget(m_tabs);
    m_editorSplitter->addWidget(m_results);
    m_editorSplitter->setStretchFactor(0, 3);
    m_editorSplitter->setStretchFactor(1, 2);
    m_results->hide();
    auto *editorLayout = new QVBoxLayout(m_editorArea);
    editorLayout->setContentsMargins(0, 0, 0, 0);
    editorLayout->setSpacing(RoundedPanel::Gap);
    editorLayout->addWidget(m_recoveryBar);
    editorLayout->addWidget(m_diskBar);
    editorLayout->addWidget(m_editorSplitter, 1);
    editorLayout->addWidget(m_findBar);

    auto *treeLayout = new QVBoxLayout(m_treePanel);
    treeLayout->setContentsMargins(8, 8, 4, 8);
    treeLayout->setSpacing(6);
    m_treeMenuButton = new MenuButton(menu, m_treePanel);
    auto *title = new QLabel(tr("Cahier"), m_treePanel);
    title->setToolTip(ToolTip::plain(m_dir));
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    header->addWidget(m_treeMenuButton);
    header->addWidget(title, 1);
    treeLayout->addLayout(header);
    treeLayout->addWidget(m_fileTree, 1);

    m_splitter->addWidget(m_treePanel);
    m_splitter->addWidget(m_editorArea);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({250, 950});
    for (QSplitter *splitter : {m_splitter, m_editorSplitter}) {
        splitter->setChildrenCollapsible(false);
        splitter->setHandleWidth(RoundedPanel::Gap);
    }
    m_splitter->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, RoundedPanel::Gap, 0);
    RoundedPanel::install(m_treePanel);
    RoundedPanel::install(m_tabs, QPalette::AlternateBase);
    RoundedPanel::install(m_results);
    RoundedPanel::install(m_findBar);
    RoundedPanel::install(m_diskBar, QPalette::NoRole);
    RoundedPanel::install(m_recoveryBar, QPalette::NoRole);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_splitter);

    m_tabsMenuButton = new MenuButton(menu, m_tabs);
    m_tabsMenuButton->hide();   // montré quand l'arbre est caché
    setTreeVisible(true);
}

void NotebookSpace::connectParts()
{
    connect(m_fileTree, &FileTree::fileActivated, this, [this](const QString &path) { m_tabs->openFile(path); });
    connect(m_fileTree, &FileTree::searchInFolderRequested, m_search, &SearchController::searchInFolder);
    connect(m_fileTree, &FileTree::newFileRequested, this,
            [this](const QString &dir) { newNote(dir == m_dir ? QString() : dir); });
    connect(m_fileTree, &FileTree::newDrawingRequested, m_fileActions,
            [this](const QString &dir) { m_fileActions->newDrawing(dir, DrawingTab::suffix()); });
    connect(m_fileTree, &FileTree::newFolderRequested, m_fileActions, &FileActions::newFolder);
    // Frappe encore en attente écrite avant que le fichier ne change de nom ou ne parte.
    connect(m_fileTree, &FileTree::renameRequested, this, [this](const QString &path) {
        m_saver->flush();
        m_fileActions->rename(path);
    });
    connect(m_fileTree, &FileTree::trashRequested, this, [this](const QString &path) {
        m_saver->flush();
        m_fileActions->trash(path);
    });
    connect(m_fileActions, &FileActions::created, this, [this](const QString &path, bool isDir) {
        m_fileTree->reveal(path);
        if (!isDir)
            m_tabs->openFile(path);
    });
    connect(m_fileActions, &FileActions::renamed, this,
            [this](const QString &, const QString &to) { m_fileTree->reveal(to); });

    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &NotebookSpace::showEditor);
    connect(m_tabs, &EditorTabs::editorOpened, this, [this](EditorTab *editor) {
        connect(editor, &EditorTab::filePathChanged, this, [this, editor] { updateDrawing(editor); });
        updateDrawing(editor);
    });
    connect(m_tabs, &EditorTabs::editorClosing, this, [](EditorTab *editor) {
        if (DrawingTab *drawing = DrawingTab::of(editor))
            drawing->sync();
    });
    connect(m_search, &SearchController::resultsShown, this, [this] {
        closeMarkdown();
        sizeSidePage(m_results);
    });

    connect(m_findBar, &FindBar::message, this, &NotebookSpace::message);
    connect(m_search, &SearchController::message, this, &NotebookSpace::message);
    connect(m_fileSync, &FileSyncController::message, this, &NotebookSpace::message);
    connect(m_saver, &NoteSaver::failed, this, &NotebookSpace::message);
    connect(m_tabs, &EditorTabs::errorOccurred, this, &NotebookSpace::errorOccurred);
    connect(m_search, &SearchController::errorOccurred, this, &NotebookSpace::errorOccurred);
    connect(m_fileSync, &FileSyncController::errorOccurred, this, &NotebookSpace::errorOccurred);
    connect(m_fileActions, &FileActions::errorOccurred, this, &NotebookSpace::errorOccurred);

    // Fermer une note l'enregistre sans rien demander, sauf si le disque a changé entre-temps.
    m_tabs->setCloseAsker([this](EditorTab *editor) {
        m_saver->flush();
        if (!editor->isModified())
            return EditorTabs::CloseChoice::Discard;   // écrite à l'instant
        const auto answer = QMessageBox::question(
            this, tr("Note modifiée ailleurs"),
            tr("%1 a changé sur le disque, ou n'a pas pu être enregistrée.\nGarder la version de l'éditeur ?")
                .arg(editor->displayName()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        return answer == QMessageBox::Save      ? EditorTabs::CloseChoice::Save
               : answer == QMessageBox::Discard ? EditorTabs::CloseChoice::Discard
                                                : EditorTabs::CloseChoice::Cancel;
    });

    // Fenêtre ou application quittée : rien n'attend dans l'éditeur.
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive)
            m_saver->flush();
    });

    m_sessionTimer->setSingleShot(true);
    m_sessionTimer->setInterval(1000);
    connect(m_sessionTimer, &QTimer::timeout, this, &NotebookSpace::saveSession);
    connect(m_tabs, &EditorTabs::currentEditorChanged, m_sessionTimer, qOverload<>(&QTimer::start));
}

void NotebookSpace::showEditor(EditorTab *editor)
{
    m_findBar->setEditor(textEditor());
    m_fileTree->setCurrentFile(editor && !editor->isUntitled() ? editor->filePath() : QString());
    if (m_markdown && !m_markdown->isHidden()) {
        if (MarkdownView::supports(editor))
            m_markdown->setEditor(editor, m_dir);
        else if (!m_tabs->editors().contains(m_markdown->editor()))
            closeMarkdown();
    }
    Q_EMIT currentEditorChanged(editor);
}

// --- Dessins --------------------------------------------------------------------

EditorTab *NotebookSpace::textEditor() const
{
    EditorTab *editor = m_tabs->currentEditor();
    return editor && !editor->isTextHidden() ? editor : nullptr;
}

bool NotebookSpace::runDrawingCommand(const QString &id)
{
    const DrawingTab *drawing = DrawingTab::of(m_tabs->currentEditor());
    return drawing && drawing->isActive() && drawing->page()->runCommand(id);
}

void NotebookSpace::updateDrawing(EditorTab *editor)
{
    DrawingTab *drawing = DrawingTab::of(editor);
    if (DrawingTab::supports(editor->filePath()) == (drawing != nullptr))
        return;
    if (drawing) {   // renommé : redevient du texte
        drawing->remove();
    } else {
        drawing = new DrawingTab(editor);
        drawing->setTheme(m_theme);
        connect(drawing, &DrawingTab::message, this, &NotebookSpace::message);
        connect(m_saver, &NoteSaver::flushing, drawing, &DrawingTab::sync);
        connect(drawing, &DrawingTab::activeChanged, this, [this, editor] {
            if (editor == m_tabs->currentEditor())
                showEditor(editor);
        });
        if (!drawing->isActive())
            Q_EMIT message(tr("%1 n'est pas un dessin lisible : montré comme texte").arg(editor->displayName()));
    }
    if (editor == m_tabs->currentEditor())
        showEditor(editor);
}

// --- Ouverture, enregistrement --------------------------------------------------

void NotebookSpace::restore()
{
    m_templates.installDefaults(QDir(stateDir(m_dir)).filePath(QStringLiteral("templates")));
    const SessionStore::Session session = m_sessions.session({});
    const QDir root(m_dir);
    EditorTab *current = nullptr;
    for (qsizetype i = 0; i < session.files.size(); ++i) {
        // Chemins relatifs au cahier, qui peut être déplacé ; jamais rien d'extérieur.
        const QString path = QFileInfo(root.filePath(session.files.at(i).path)).canonicalFilePath();
        if (!path.startsWith(m_dir + QLatin1Char('/')) || !QFileInfo(path).isFile())
            continue;
        EditorTab *editor = m_tabs->openFile(path);
        if (!editor)
            continue;
        editor->goTo(session.files.at(i).line, session.files.at(i).column);
        if (i == session.current)
            current = editor;
    }
    if (current)
        m_tabs->setCurrentWidget(current);
    m_sessionActive = true;
    RecoveryOffer::show(m_recoveryBar, m_backups);
}

void NotebookSpace::saveSession()
{
    if (!m_sessionActive || (m_guard && !m_guard()))
        return;
    const QDir root(m_dir);
    SessionStore::Session session;
    for (EditorTab *editor : m_tabs->editors()) {
        if (editor->isUntitled())
            continue;
        int line = 0;
        int column = 0;
        editor->getCursorPosition(&line, &column);
        if (editor == m_tabs->currentEditor())
            session.current = static_cast<int>(session.files.size());
        session.files << SessionStore::File{root.relativeFilePath(editor->filePath()), line, column};
    }
    m_sessions.save(session);
}

bool NotebookSpace::saveAll()
{
    const bool clean = m_saver->flush();
    saveSession();
    return clean;
}

bool NotebookSpace::prepareClose()
{
    saveAll();
    if (!m_tabs->confirmCloseAll())
        return false;
    m_sessionActive = false;
    m_backups->finish();
    return true;
}

// --- Réglages -------------------------------------------------------------------

void NotebookSpace::applySettings(const EditorSettings &settings, const Theme &theme)
{
    // Des notes, pas du code : lignes repliées, sans numéros.
    EditorSettings notes = settings;
    notes.wordWrap = true;
    notes.showLineNumbers = false;
    m_theme = theme;
    m_tabs->applySettings(notes, theme);
    m_findBar->setTheme(theme);
    m_results->setTheme(theme);
    m_fileTree->setTheme(theme);
    if (m_markdown)
        m_markdown->setTheme(theme);
    for (EditorTab *editor : m_tabs->editors())
        if (DrawingTab *drawing = DrawingTab::of(editor))
            drawing->setTheme(theme);
}

void NotebookSpace::setReservedKeys(const QList<QKeySequence> &keys)
{
    m_tabs->setReservedKeys(keys);
}

void NotebookSpace::setSnippetLibrary(const SnippetLibrary *library)
{
    m_tabs->setSnippetLibrary(library);
}

// --- Commandes ------------------------------------------------------------------

void NotebookSpace::newNote(const QString &dir)
{
    const QString title = tr("Nouvelle note");
    const NewNote choice = m_askNote(m_templates.names());
    QString name = choice.name.trimmed();
    if (name.isEmpty())
        return;
    // Extensions connues seulement : le point de « Dr. Martin » n'en annonce pas une.
    static const QStringList known = {QStringLiteral(".md"), QStringLiteral(".txt"), DrawingTab::suffix()};
    const auto extension = std::find_if(known.cbegin(), known.cend(), [&name](const QString &suffix) {
        return name.endsWith(suffix, Qt::CaseInsensitive);
    });
    const QString heading = extension == known.cend() ? name : name.chopped(extension->size());
    if (extension == known.cend())
        name += known.first();

    NoteTemplates::Note note;
    if (!choice.templateName.isEmpty()
        && !m_templates.instantiate(choice.templateName, heading, QDateTime::currentDateTime(), &note)) {
        Q_EMIT errorOccurred(title, tr("Modèle « %1 » illisible.").arg(choice.templateName));
        return;
    }
    QString folder = dir;
    if (folder.isEmpty()) {
        folder = m_templates.folderPath(note.folder);
        if (folder.isEmpty() || !QDir().mkpath(folder)) {
            Q_EMIT errorOccurred(title, tr("Dossier « %1 » du modèle refusé : il doit être dans le cahier.").arg(note.folder));
            return;
        }
    }
    if (!m_fileActions->create(title, folder, name, note.text.toUtf8()))
        return;
    // Ouverte par FileActions::created.
    if (EditorTab *editor = m_tabs->findEditor(QDir(folder).filePath(name)); editor && note.line >= 0)
        editor->goTo(note.line, note.column);
}

void NotebookSpace::newDrawing()
{
    m_fileActions->newDrawing(m_dir, DrawingTab::suffix());
}

void NotebookSpace::setTreeVisible(bool visible)
{
    m_treePanel->setVisible(visible);
    m_tabs->setLeadingWidget(visible ? nullptr : m_tabsMenuButton);
}

void NotebookSpace::toggleTree()
{
    setTreeVisible(m_treePanel->isHidden());
}

MenuButton *NotebookSpace::menuButton() const
{
    return m_treePanel->isHidden() ? m_tabsMenuButton : m_treeMenuButton;
}

void NotebookSpace::toggleFinder(bool openNotesOnly)
{
    if (!m_finder)
        m_finder = new FileFinder(m_tabs, m_index, window());
    m_finder->toggle(openNotesOnly ? FileFinder::Source::OpenFiles : FileFinder::Source::Project);
}

void NotebookSpace::findInNotebook()
{
    m_search->searchInFolder(m_dir);
}

void NotebookSpace::focusEditor()
{
    if (EditorTab *editor = m_tabs->currentEditor())
        editor->setFocus(Qt::ShortcutFocusReason);
    else
        m_fileTree->setFocus(Qt::ShortcutFocusReason);
}

void NotebookSpace::sizeSidePage(QWidget *page)
{
    const int side = m_editorSplitter->width() * 2 / 5;
    QList<int> sizes(m_editorSplitter->count(), 0);
    sizes[0] = m_editorSplitter->width() - side - m_editorSplitter->handleWidth();
    sizes[m_editorSplitter->indexOf(page)] = side;
    m_editorSplitter->setSizes(sizes);
}

void NotebookSpace::toggleMarkdown()
{
    if (m_markdown && !m_markdown->isHidden()) {
        closeMarkdown();
        return;
    }
    EditorTab *editor = m_tabs->currentEditor();
    if (!MarkdownView::supports(editor)) {
        Q_EMIT message(tr("L'onglet courant n'est pas du Markdown"));
        return;
    }
    if (!m_markdown) {
        m_markdown = new MarkdownView(m_editorSplitter);
        RoundedPanel::install(m_markdown);
        m_editorSplitter->addWidget(m_markdown);
        m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_markdown), 2);
        m_markdown->setTheme(m_theme);
        connect(m_markdown, &MarkdownView::closeRequested, this, &NotebookSpace::closeMarkdown);
        connect(m_markdown, &MarkdownView::message, this, &NotebookSpace::message);
        connect(m_markdown, &MarkdownView::openRequested, this, [this](const QString &path) { m_tabs->openFile(path); });
        connect(m_markdown, &MarkdownView::externalRequested, this,
                [](const QUrl &url) { QDesktopServices::openUrl(url); });
    }
    if (!m_results->isHidden())
        m_search->closeResults();
    m_markdown->show();
    sizeSidePage(m_markdown);
    m_markdown->setEditor(editor, m_dir);
}

void NotebookSpace::closeMarkdown()
{
    if (!m_markdown || m_markdown->isHidden())
        return;
    const bool hadFocus = m_markdown->isAncestorOf(QApplication::focusWidget());
    m_markdown->hide();
    m_markdown->setEditor(nullptr, {});
    if (hadFocus)
        focusEditor();
}
