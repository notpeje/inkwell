#include "notebook/NotebookSpace.h"

#include "app/BackupStore.h"
#include "app/FileActions.h"
#include "app/FileSyncController.h"
#include "app/RecoveryOffer.h"
#include "ai/AiNoteWriter.h"
#include "app/SearchController.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "draw/DrawImage.h"
#include "draw/DrawPage.h"
#include "notebook/BacklinkFinder.h"
#include "notebook/FrontMatter.h"
#include "notebook/DrawingTab.h"
#include "notebook/TodoList.h"
#include "notebook/TodoPage.h"
#include "notebook/TodoTab.h"
#include "notebook/NewNoteDialog.h"
#include "notebook/NoteLinks.h"
#include "notebook/NoteSaver.h"
#include "notebook/NoteTableView.h"
#include "project/FileTree.h"
#include "project/ProjectIndex.h"
#include "ui/AiProposalView.h"
#include "ui/DiskChangeBar.h"
#include "ui/FileFinder.h"
#include "ui/FindBar.h"
#include "ui/MarkdownBrowser.h"
#include "ui/MarkdownView.h"
#include "ui/MenuButton.h"
#include "ui/NoticeBar.h"
#include "ui/RoundedPanel.h"
#include "ui/SearchResultsView.h"
#include "ui/ToolTip.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSaveFile>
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
    , m_backups(new BackupStore(stateDir(dir), m_tabs, this, dir))
    , m_index(new ProjectIndex(this))
    , m_notes(new NoteIndex(dir, QDir(stateDir(dir)).filePath(QStringLiteral("index.json")),
                            QDir(NoteTemplates(dir).dir()).dirName(), this))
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
    m_search->setSkippedSuffixes({DrawingTab::suffix(), TodoTab::suffix()});
    m_fileTree->setRootPath(m_dir);
    m_askNote = [this](const QStringList &templates) -> NewNote {
        NewNoteDialog dialog(templates, this);
        dialog.setTemplateName(m_preferredTemplate);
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
    delete m_finder;   // suivent m_tabs et les index, sans être nos enfants
    delete m_backlinks;
}

BacklinkFinder *NotebookSpace::backlinkFinder() const
{
    return m_backlinks;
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

QString NotebookSpace::intruderInState(const QString &dir)
{
    const QString state = stateDir(dir);
    if (QFileInfo(state).isSymLink())
        return state;
    for (QDirIterator it(state, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                         QDirIterator::Subdirectories); it.hasNext();) {
        const QFileInfo info = it.nextFileInfo();
        if (info.isSymLink() || (!info.isFile() && !info.isDir()))
            return info.filePath();
    }
    return {};
}

void NotebookSpace::abandon()
{
    m_sessionActive = false;
    for (EditorTab *editor : m_tabs->editors())
        if (DrawingTab *drawing = DrawingTab::of(editor))
            drawing->sync();
        else if (TodoTab *todo = TodoTab::of(editor))
            todo->sync();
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
        m_notes->ensureReady();   // où mènent les liens avant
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
            [this](const QString &from, const QString &to) {
                m_fileTree->reveal(to);
                updateLinks(from, to);
            });
    connect(m_fileActions, &FileActions::created, m_notes, [this](const QString &path, bool isDir) {
        if (!isDir)
            m_notes->updateFile(path);
    });
    connect(m_fileActions, &FileActions::changed, m_notes, &NoteIndex::refresh);
    connect(m_tabs, &EditorTabs::fileSaved, this, [this](const QString &path) {
        m_notes->updateFile(path);
        // Dessin montré dans l'aperçu de la note d'à côté.
        if (m_markdown && !m_markdown->isHidden() && DrawingTab::supports(path))
            m_markdown->refresh();
    });

    connect(m_tabs, &EditorTabs::currentEditorChanged, this, &NotebookSpace::showEditor);
    connect(m_tabs, &EditorTabs::fileShown, this, &NotebookSpace::closeTable);
    connect(m_search, &SearchController::resultsShown, this, &NotebookSpace::closeTable);
    connect(m_tabs, &EditorTabs::editorOpened, this, [this](EditorTab *editor) {
        connect(editor, &EditorTab::filePathChanged, this, [this, editor] {
            updateDrawing(editor);
            updateTodo(editor);
        });
        auto *links = new NoteLinks(editor, m_notes);
        links->setTheme(m_theme);
        connect(links, &NoteLinks::followRequested, this,
                [this, editor](const WikiLinks::Link &link) { followLink(editor, link); });
        updateDrawing(editor);
        updateTodo(editor);
    });
    connect(m_tabs, &EditorTabs::editorClosing, this, [](EditorTab *editor) {
        if (DrawingTab *drawing = DrawingTab::of(editor))
            drawing->sync();
        else if (TodoTab *todo = TodoTab::of(editor))
            todo->sync();
    });
    connect(m_search, &SearchController::resultsShown, this, [this] {
        closeMarkdown();
        m_previewSized = false;
        sizeSidePage(m_results);
    });

    connect(m_search, &SearchController::resultsClosed, this, &NotebookSpace::showMarkdown);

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
        else   // notes changées par un autre programme entre-temps
            m_notes->refresh();
    });

    m_sessionTimer->setSingleShot(true);
    m_sessionTimer->setInterval(1000);
    connect(m_sessionTimer, &QTimer::timeout, this, &NotebookSpace::saveSession);
    connect(m_tabs, &EditorTabs::currentEditorChanged, m_sessionTimer, qOverload<>(&QTimer::start));
}

void NotebookSpace::showEditor(EditorTab *editor)
{
    // La proposition ne vaut que pour sa note.
    if (isRewriting() && editor != m_writer->editor())
        closeProposal(false);
    m_findBar->setEditor(textEditor());
    m_fileTree->setCurrentFile(editor && !editor->isUntitled() ? editor->filePath() : QString());
    if (m_sessionActive)   // pas à chaque onglet rouvert par restore
        showMarkdown();
    Q_EMIT currentEditorChanged(editor);
}

// --- Dessins --------------------------------------------------------------------

EditorTab *NotebookSpace::textEditor() const
{
    EditorTab *editor = m_tabs->currentEditor();
    return editor && !editor->isTextHidden() && !isTableShown() ? editor : nullptr;
}

bool NotebookSpace::runDrawingCommand(const QString &id)
{
    if (isTableShown()) {
        if (id == QLatin1String("core:copy"))
            m_table->copyCell();
        return true;   // rien d'autre n'a de sens, et surtout pas sur la note cachée
    }
    if (const TodoTab *todo = TodoTab::of(m_tabs->currentEditor()))
        return todo->isActive() && todo->page()->runCommand(id);
    const DrawingTab *drawing = DrawingTab::of(m_tabs->currentEditor());
    return drawing && drawing->isActive() && drawing->page()->runCommand(id);
}

void NotebookSpace::updateTodo(EditorTab *editor)
{
    TodoTab *todo = TodoTab::of(editor);
    if (TodoTab::supports(editor->filePath()) == (todo != nullptr))
        return;
    if (todo) {   // renommé : redevient du texte
        todo->remove();
    } else {
        todo = new TodoTab(editor);
        todo->setTheme(m_theme);
        connect(todo, &TodoTab::message, this, &NotebookSpace::message);
        connect(m_saver, &NoteSaver::flushing, todo, &TodoTab::sync);
        connect(todo, &TodoTab::activeChanged, this, [this, editor] {
            if (editor == m_tabs->currentEditor())
                showEditor(editor);
        });
    }
    if (editor == m_tabs->currentEditor())
        showEditor(editor);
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
    ensureTodo();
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
    showMarkdown();
    m_notes->refresh();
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
    if (m_table)
        m_table->saveState();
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
    if (m_proposal)
        m_proposal->setTheme(theme);
    for (EditorTab *editor : m_tabs->editors()) {
        if (DrawingTab *drawing = DrawingTab::of(editor))
            drawing->setTheme(theme);
        if (TodoTab *todo = TodoTab::of(editor))
            todo->setTheme(theme);
        if (auto *links = editor->findChild<NoteLinks *>(Qt::FindDirectChildrenOnly))
            links->setTheme(theme);
    }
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

QString NotebookSpace::todoPath() const
{
    // Nom fixe, pas traduit : la même liste quelle que soit la langue.
    return QDir(m_dir).filePath(QStringLiteral("Tâches") + TodoTab::suffix());
}

bool NotebookSpace::ensureTodo()
{
    QFile file(todoPath());
    if (file.exists())
        return true;
    const QByteArray json = TodoList().toJson();
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)   // jamais par-dessus une autre
        || file.write(json) != json.size() || !file.flush()) {
        Q_EMIT message(tr("Impossible de créer %1 : %2").arg(QFileInfo(file).fileName(), file.errorString()));
        return false;
    }
    return true;
}

void NotebookSpace::openTodo()
{
    if (ensureTodo())   // supprimée depuis l'ouverture du cahier : refaite
        m_tabs->openFile(todoPath());
}

void NotebookSpace::insertDrawing()
{
    EditorTab *editor = textEditor();
    if (!MarkdownView::supports(editor)) {
        Q_EMIT message(tr("Un dessin s'insère dans une note"));
        return;
    }
    m_notes->ensureReady();
    const QString path = m_fileActions->newDrawing(QFileInfo(editor->filePath()).absolutePath(), DrawingTab::suffix());
    if (path.isEmpty())
        return;
    const QString text = QStringLiteral("![[%1]]").arg(m_notes->linkText(m_notes->relative(path)));
    int line = 0;
    int column = 0;
    editor->getCursorPosition(&line, &column);
    editor->insert(text);
    editor->setCursorPosition(line, column + int(text.size()));
}

// --- Liens ----------------------------------------------------------------------

bool NotebookSpace::isTableShown() const
{
    return m_table && !m_table->isHidden();
}

bool NotebookSpace::focusTableFilter()
{
    if (const TodoTab *todo = TodoTab::of(m_tabs->currentEditor()); todo && todo->isActive() && !isTableShown()) {
        todo->page()->focusSearch();
        return true;
    }
    if (!isTableShown())
        return false;
    m_table->focusFilter();
    return true;
}

void NotebookSpace::toggleTable()
{
    if (isTableShown()) {
        closeTable();
        return;
    }
    m_saver->flush();
    m_notes->ensureReady();
    if (!m_table) {
        m_table = new NoteTableView(m_notes, &m_templates, QDir(stateDir(m_dir)).filePath(QStringLiteral("tables.json")), m_editorArea);
        m_table->hide();
        RoundedPanel::install(m_table, QPalette::AlternateBase);
        static_cast<QVBoxLayout *>(m_editorArea->layout())->insertWidget(m_editorArea->layout()->indexOf(m_editorSplitter), m_table, 1);
        m_table->setGuard([this] { return !m_guard || m_guard(); });
        m_table->setEditor([this](const QString &file, const QString &key, const QString &value) { return setProperty(file, key, value); });
        connect(m_table, &NoteTableView::openRequested, this, [this](const QString &file) { m_tabs->openFile(m_notes->absolute(file)); });
        connect(m_table, &NoteTableView::newRequested, this, [this](const QString &type) {
            m_preferredTemplate = m_templates.forType(type).name;
            newNote();
            m_preferredTemplate.clear();
        });
        connect(m_table, &NoteTableView::closeRequested, this, &NotebookSpace::closeTable);
    }
    const EditorTab *editor = m_tabs->currentEditor();
    const auto note = editor ? m_notes->notes().constFind(m_notes->relative(editor->filePath())) : m_notes->notes().cend();
    m_findBar->hide();
    m_editorSplitter->hide();   // ni onglets ni aperçu : toute la place
    m_table->show();
    m_table->refresh(note == m_notes->notes().cend() ? QString()
                                                     : FrontMatter::value(note->content.properties, QStringLiteral("type")));
    m_table->focusTable();
    m_findBar->setEditor(nullptr);
    Q_EMIT currentEditorChanged(m_tabs->currentEditor());
}

void NotebookSpace::closeTable()
{
    if (!isTableShown())
        return;
    m_table->saveState();
    m_table->hide();
    m_editorSplitter->show();
    showEditor(m_tabs->currentEditor());
    focusEditor();
}

void NotebookSpace::followLinkAtCaret()
{
    if (isTableShown()) {
        m_table->openCurrent();
        return;
    }
    EditorTab *editor = textEditor();
    const auto *links = editor ? editor->findChild<NoteLinks *>(Qt::FindDirectChildrenOnly) : nullptr;
    if (const auto link = links ? links->linkAtCaret() : std::nullopt)
        followLink(editor, *link);
    else
        Q_EMIT message(tr("Pas de lien [[…]] sous le curseur"));
}

void NotebookSpace::followLink(EditorTab *editor, const WikiLinks::Link &link)
{
    const QString title = tr("Suivre le lien");
    m_notes->ensureReady();
    const QString from = m_notes->relative(editor->filePath());
    EditorTab *opened = editor;
    if (const QString file = m_notes->resolve(link.target, from); !file.isEmpty()) {
        opened = m_tabs->openFile(m_notes->absolute(file));
    } else if (!link.target.isEmpty()) {
        // Absente : créée, à côté de la note ou dans le dossier écrit dans le lien.
        QString name = link.target.section(QLatin1Char('/'), -1);
        QString folder = QFileInfo(editor->filePath()).absolutePath();
        static const QStringList images = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                           QStringLiteral("gif"), QStringLiteral("webp"), QStringLiteral("bmp"),
                                           QStringLiteral("svg"), QStringLiteral("pdf")};
        if (images.contains(QFileInfo(name).suffix().toLower())) {
            Q_EMIT message(tr("Fichier introuvable : %1").arg(link.target));
            return;
        }
        if (link.target.contains(QLatin1Char('/'))) {
            folder = m_templates.folderPath(link.target.section(QLatin1Char('/'), 0, -2));
            if (folder.isEmpty() || !QDir().mkpath(folder)) {
                Q_EMIT errorOccurred(title, tr("Ce lien sort du cahier : %1").arg(link.target));
                return;
            }
        }
        QByteArray content;
        if (!DrawingTab::supports(name)) {
            if (name.endsWith(QLatin1String(".md"), Qt::CaseInsensitive))
                name.chop(3);
            content = "# " + name.toUtf8() + "\n\n";
            name += QStringLiteral(".md");
        }
        if (m_fileActions->create(title, folder, name, content))
            Q_EMIT message(tr("Créé : %1").arg(m_notes->relative(QDir(folder).filePath(name))));
        return;
    }
    if (!opened || link.heading.isEmpty())
        return;
    static const QRegularExpression heading(QStringLiteral("\\A {0,3}#{1,6}\\s+(.*?)\\s*#*\\s*\\z"));
    for (int line = 0; line < opened->lines(); ++line) {
        const auto match = heading.match(opened->text(line));
        if (match.hasMatch() && match.captured(1).compare(link.heading, Qt::CaseInsensitive) == 0) {
            opened->goTo(line);
            return;
        }
    }
    Q_EMIT message(tr("Titre introuvable : %1").arg(link.heading));
}

void NotebookSpace::toggleBacklinks()
{
    if (isTableShown())
        return;   // la note courante est cachée
    const EditorTab *editor = m_tabs->currentEditor();
    if (!editor)
        return;
    m_saver->flush();
    m_notes->ensureReady();
    if (!m_backlinks)
        m_backlinks = new BacklinkFinder(m_tabs, m_notes, window());
    m_backlinks->toggle(editor->filePath());
}

void NotebookSpace::updateLinks(const QString &from, const QString &to)
{
    const QList<NoteIndex::Change> changes = m_notes->rename(m_notes->relative(from), m_notes->relative(to));
    int done = 0;
    QStringList failed;
    for (const NoteIndex::Change &change : changes) {
        if (rewriteLinks(change))
            ++done;
        else
            failed << change.note;
    }
    if (!failed.isEmpty())
        Q_EMIT errorOccurred(tr("Renommer"), tr("Liens non mis à jour dans :\n%1").arg(failed.join(QLatin1Char('\n'))));
    else if (done > 0)
        Q_EMIT message(done == 1 ? tr("Liens mis à jour dans 1 note") : tr("Liens mis à jour dans %1 notes").arg(done));
}

bool NotebookSpace::rewriteLinks(const NoteIndex::Change &change)
{
    return rewriteNote(change.note, [&change](const QString &text) -> std::optional<QString> {
        return WikiLinks::retarget(text, change.targets);
    });
}

bool NotebookSpace::setProperty(const QString &file, const QString &key, const QString &value)
{
    bool refused = false;
    const bool done = rewriteNote(file, [&](const QString &text) {
        const auto changed = FrontMatter::set(text, key, value);
        refused = !changed;
        return changed;
    });
    if (refused)
        Q_EMIT message(tr("« %1 » est trop particulier pour le tableau : à changer dans la note").arg(key));
    else if (!done)
        Q_EMIT message(tr("%1 n'a pas pu être modifiée").arg(file));
    else
        m_saver->flush();   // note ouverte : écrite tout de suite, le tableau la relit
    return done;
}

bool NotebookSpace::rewriteNote(const QString &note, const std::function<std::optional<QString>(const QString &)> &change)
{
    if (m_guard && !m_guard())
        return false;
    const QString path = m_notes->absolute(note);
    if (EditorTab *editor = m_tabs->findEditor(path)) {   // annulable ; NoteSaver l'écrira
        const auto text = change(editor->text());
        if (!text)
            return false;
        int line = 0;
        int column = 0;
        editor->getCursorPosition(&line, &column);
        editor->restoreText(*text, editor->encoding());
        editor->setCursorPosition(line, std::min(column, editor->lineLength(line)));
        return true;
    }
    QFile file(path);
    if (QFileInfo(path).isSymLink() || !file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = file.readAll();
    file.close();
    const QString text = QString::fromUtf8(data);
    const bool bom = data.startsWith("\xEF\xBB\xBF");
    const auto encode = [bom](const QString &s) { return (bom ? QByteArray("\xEF\xBB\xBF") : QByteArray()) + s.toUtf8(); };
    if (encode(text) != data)   // pas de l'UTF-8 : la réécrire l'abîmerait
        return false;
    const auto result = change(text);
    if (!result)
        return false;
    QSaveFile out(path);
    const QByteArray changed = encode(*result);
    if (!out.open(QIODevice::WriteOnly) || out.write(changed) != changed.size() || !out.commit())
        return false;
    m_notes->updateFile(path);
    return true;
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
    closeTable();
    m_search->searchInFolder(m_dir);
}

void NotebookSpace::focusEditor()
{
    if (isTableShown()) {
        m_table->focusTable();
        return;
    }
    if (EditorTab *editor = m_tabs->currentEditor())
        editor->setFocus(Qt::ShortcutFocusReason);
    else
        m_fileTree->setFocus(Qt::ShortcutFocusReason);
}

void NotebookSpace::sizeSidePage(QWidget *page)
{
    if (!isVisible()) {   // première ouverture : largeur connue une fois le cahier affiché
        QTimer::singleShot(0, this, [this, page = QPointer<QWidget>(page)] {
            if (page && isVisible() && !page->isHidden())
                sizeSidePage(page);
        });
        return;
    }
    const int width = m_editorSplitter->width();
    const int side = width * 2 / 5;
    QList<int> sizes(m_editorSplitter->count(), 0);
    sizes[0] = width - side - m_editorSplitter->handleWidth();
    sizes[m_editorSplitter->indexOf(page)] = side;
    m_editorSplitter->setSizes(sizes);
}

void NotebookSpace::showMarkdown()
{
    // Les résultats et la réécriture prennent sa place un moment.
    if (isTableShown() || !m_results->isHidden() || isRewriting())
        return;
    EditorTab *editor = m_tabs->currentEditor();
    if (!MarkdownView::supports(editor)) {   // dessin : toute la place pour lui
        closeMarkdown();
        return;
    }
    if (!m_markdown) {
        m_markdown = new MarkdownView(m_editorSplitter);
        m_markdown->setClosable(false);
        m_markdown->hide();   // sinon montré par addWidget, sans passer par sizeSidePage
        RoundedPanel::install(m_markdown);
        m_editorSplitter->addWidget(m_markdown);
        m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_markdown), 2);
        m_markdown->setTheme(m_theme);
        m_markdown->setFilter([this](const QString &text, const QString &path) {
            return WikiLinks::toMarkdown(text, [this, from = m_notes->relative(path)](const QString &target) {
                return m_notes->resolve(target, from);
            });
        });
        m_markdown->browser()->setImageLoader([this](const QString &path, int wanted, int page) {
            return DrawingTab::supports(path) ? DrawImage::render(path, wanted, page, m_theme.isDark, m_theme.background)
                                              : QImage();
        });
        connect(m_notes, &NoteIndex::updated, m_markdown, [this] {
            if (!m_markdown->isHidden())
                m_markdown->refresh();
        });
        connect(m_markdown, &MarkdownView::closeRequested, this, &NotebookSpace::focusEditor);   // échap
        connect(m_markdown, &MarkdownView::message, this, &NotebookSpace::message);
        connect(m_markdown, &MarkdownView::openRequested, this, [this](const QString &path) { m_tabs->openFile(path); });
        connect(m_markdown, &MarkdownView::externalRequested, this,
                [](const QUrl &url) { QDesktopServices::openUrl(url); });
    }
    if (m_markdown->isHidden()) {
        m_markdown->show();
        if (!std::exchange(m_previewSized, true))   // ensuite, largeur choisie gardée
            sizeSidePage(m_markdown);
    }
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

// --- Réécriture par l'IA --------------------------------------------------------

bool NotebookSpace::isRewriting() const
{
    return m_proposal && !m_proposal->isHidden();
}

void NotebookSpace::rewriteWithAi(AiClient *client, const AiSettings &settings, bool draft)
{
    EditorTab *editor = textEditor();
    if (!editor || !MarkdownView::supports(editor)) {
        Q_EMIT message(tr("IA : ouvrir d'abord une note"));
        return;
    }
    if (isRewriting()) {
        m_proposal->focusProposal();
        return;
    }
    if (!m_writer) {
        m_writer = new AiNoteWriter(client, this);
        connect(m_writer, &AiNoteWriter::message, this, &NotebookSpace::message);
        connect(m_writer, &AiNoteWriter::failed, this, [this](const QString &error) {
            if (isRewriting())
                m_proposal->showError(error);
        });
        connect(m_writer, &AiNoteWriter::proposed, this, [this](const QString &original, const QString &proposal) {
            if (!isRewriting() || !m_writer->editor())
                return;
            // Le clavier va à la page s'il était dans la note ou dans la page : accepter ou
            // refuser tout de suite.
            const bool focus = m_writer->editor()->hasFocus() || m_proposal->isAncestorOf(QApplication::focusWidget());
            m_proposal->showProposal(m_writer->editor(), original, proposal);
            if (focus)
                m_proposal->focusProposal();
        });
    }
    // Modèle de la note, d'après la propriété « type: » ; pour une fiche à rédiger, sinon
    // d'après son dossier (note créée à la main dans « Contacts »).
    const QString type = FrontMatter::value(FrontMatter::read(editor->text()), QStringLiteral("type"));
    QString name = type.isEmpty() ? QString() : m_templates.forType(type).name;
    if (name.isEmpty() && draft && !editor->isUntitled()) {
        const QString folder = QDir(m_dir).relativeFilePath(QFileInfo(editor->filePath()).path());
        if (!folder.startsWith(QLatin1String("..")))
            name = m_templates.forFolder(folder);
    }
    const QString templateText = m_templates.templateText(name);
    if (draft && templateText.isEmpty()) {
        Q_EMIT message(tr("IA : pas de modèle pour cette note (ni « type: » ni dossier d'un modèle) ; "
                          "ctrl-alt-r pour une simple réécriture"));
        return;
    }
    if (!m_writer->start(editor, settings, templateText, draft ? AiNoteWriter::Mode::Draft : AiNoteWriter::Mode::Rewrite))
        return;
    AiProposalView *page = ensureProposal();
    page->showPending(draft ? tr("Rédaction") : tr("Réécriture"),
                      templateText.isEmpty() ? tr("sans modèle") : tr("modèle %1").arg(name));
    closeMarkdown();
    if (!m_results->isHidden())
        m_search->closeResults();
    page->show();
    sizeSidePage(page);
    Q_EMIT rewritingChanged();
}

AiProposalView *NotebookSpace::ensureProposal()
{
    if (m_proposal)
        return m_proposal;
    m_proposal = new AiProposalView(m_editorSplitter);
    m_proposal->hide();
    RoundedPanel::install(m_proposal);
    m_editorSplitter->addWidget(m_proposal);
    m_editorSplitter->setStretchFactor(m_editorSplitter->indexOf(m_proposal), 2);
    m_proposal->setTheme(m_theme);
    connect(m_proposal, &AiProposalView::acceptRequested, this, [this] { closeProposal(true); });
    connect(m_proposal, &AiProposalView::rejectRequested, this, [this] { closeProposal(false); });
    return m_proposal;
}

void NotebookSpace::closeProposal(bool accepted)
{
    if (!isRewriting())
        return;
    const bool hadFocus = m_proposal->isAncestorOf(QApplication::focusWidget());
    EditorTab *editor = m_writer->editor();
    m_proposal->clear();   // marques retirées avant le remplacement
    if (accepted)
        m_writer->accept();
    else
        m_writer->reject();
    m_proposal->hide();
    showMarkdown();
    if (hadFocus) {
        if (editor && editor == m_tabs->currentEditor())
            editor->setFocus(Qt::OtherFocusReason);
        else
            focusEditor();
    }
    Q_EMIT rewritingChanged();
}
