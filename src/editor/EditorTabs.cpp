#include "editor/EditorTabs.h"

#include "editor/Autocomplete.h"
#include "editor/EditorTab.h"
#include "ui/AppStyle.h"
#include "ui/ToolTip.h"

#include <QApplication>
#include <QDir>
#include <QKeyEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QTabBar>

#include <algorithm>

EditorTabs::EditorTabs(QWidget *parent)
    : QTabWidget(parent)
{
    setDocumentMode(true);
    tabBar()->setDrawBase(false);
    setLeadingWidget(nullptr);
    setTabsClosable(true);
    setMovable(true);
    tabBar()->setElideMode(Qt::ElideMiddle);
    tabBar()->setUsesScrollButtons(true);

    m_allEditors = [this] { return editors(); };
    m_askClose = [this](EditorTab *e) { return defaultAskClose(e); };
    m_askPath = [this](EditorTab *e) { return defaultAskPath(e); };

    connect(this, &QTabWidget::tabCloseRequested, this, &EditorTabs::closeTab);
    connect(this, &QTabWidget::currentChanged, this,
            [this](int index) {
                if (m_cyclePos < 0)   // pendant ctrl-tab, l'ordre reste figé
                    markUsed(editorAt(index));
                Q_EMIT currentEditorChanged(editorAt(index));
            });
}

void EditorTabs::setLeadingWidget(QWidget *widget)
{
    if (m_leading && m_leading != widget)
        m_leading->hide();
    m_leading = widget;
    if (m_leading)
        m_leading->show();
    constexpr int margin = 8;
    int inset = margin - 2;   // les pastilles ont 2 px de marge
    if (m_leading) {
        if (m_leading->parentWidget() != this) {   // venu d'une autre colonne
            m_leading->setParent(this);
            m_leading->show();
        }
        m_leading->move(margin, margin);
        m_leading->raise();
        inset = margin + m_leading->width() + 4;
    }
    AppStyle::setTabInset(this, inset);
}

EditorTab *EditorTabs::editorAt(int index) const
{
    return qobject_cast<EditorTab *>(widget(index));
}

EditorTab *EditorTabs::currentEditor() const
{
    return editorAt(currentIndex());
}

QList<EditorTab *> EditorTabs::editors() const
{
    QList<EditorTab *> list;
    for (int i = 0; i < count(); ++i)
        list << editorAt(i);
    return list;
}

EditorTab *EditorTabs::findEditor(const QString &path) const
{
    const QString wanted = EditorTab::normalizedPath(path);
    for (EditorTab *e : editors()) {
        if (!e->isUntitled() && e->filePath() == wanted)
            return e;
    }
    return nullptr;
}

void EditorTabs::applySettings(const EditorSettings &settings, const Theme &theme)
{
    m_settings = settings;
    m_theme = theme;
    for (EditorTab *e : editors())
        e->applySettings(settings, theme);
}

EditorTab *EditorTabs::openFile(const QString &path)
{
    if (EditorTab *existing = findEditor(path)) {
        setCurrentWidget(existing);
        Q_EMIT fileShown(existing);
        return existing;
    }
    auto *editor = new EditorTab(this);
    editor->applySettings(m_settings, m_theme);   // avant load : le lexer prendra ce style
    QString error;
    if (!editor->load(path, &error)) {
        editor->deleteLater();
        Q_EMIT errorOccurred(tr("Ouverture impossible"),
                             tr("Impossible d'ouvrir %1 :\n%2").arg(path, error));
        return nullptr;
    }
    addEditor(editor);
    Q_EMIT fileShown(editor);
    return editor;
}

EditorTab *EditorTabs::openRecovered(const QString &path, const QString &text, TextEncoding::Id encoding)
{
    EditorTab *editor = path.isEmpty() ? nullptr : openFile(path);
    if (!editor || editor->isModified())
        editor = newFile();
    editor->restoreText(text, encoding);
    return editor;
}

EditorTab *EditorTabs::newFile()
{
    auto *editor = new EditorTab(this);
    editor->applySettings(m_settings, m_theme);
    return addEditor(editor);
}

void EditorTabs::setReservedKeys(const QList<QKeySequence> &keys)
{
    m_reservedKeys = keys;
    for (EditorTab *e : editors())
        e->setReservedKeys(keys);
}

void EditorTabs::setSnippetLibrary(const SnippetLibrary *library)
{
    m_library = library;
    for (EditorTab *e : editors())
        e->setSnippetLibrary(library);
}

void EditorTabs::setContextActions(const QList<QAction *> &actions)
{
    m_contextActions = actions;
    for (EditorTab *e : editors())
        e->setContextActions(actions);
}

EditorTab *EditorTabs::addEditor(EditorTab *editor)
{
    attach(editor);
    Q_EMIT editorOpened(editor);
    setCurrentWidget(editor);
    editor->setFocus();
    return editor;
}

void EditorTabs::releaseEditor(EditorTab *editor)
{
    disconnect(editor, nullptr, this, nullptr);
    removeTab(indexOf(editor));
}

void EditorTabs::adoptEditor(EditorTab *editor)
{
    attach(editor);
    setCurrentWidget(editor);
}

void EditorTabs::copySettings(const EditorTabs &other)
{
    m_settings = other.m_settings;
    m_theme = other.m_theme;
    m_reservedKeys = other.m_reservedKeys;
    m_library = other.m_library;
    m_contextActions = other.m_contextActions;
    m_defaultDir = other.m_defaultDir;
}

void EditorTabs::attach(EditorTab *editor)
{
    editor->setReservedKeys(m_reservedKeys);
    editor->setContextActions(m_contextActions);
    editor->setSnippetLibrary(m_library);
    // Complétion : mots de tous les onglets ouverts.
    editor->autocomplete()->setPeers([this] {
        QList<EditorTab *> peers = m_allEditors();
        peers.removeIf([](const EditorTab *e) { return e->isTextHidden(); });
        return peers;
    });
    addTab(editor, QString());
    updateTabText(editor);

    // Nom ou état modifié changés : texte de l'onglet, et titre si c'est l'onglet courant.
    auto refresh = [this, editor] {
        updateTabText(editor);
        if (editor == currentEditor())
            Q_EMIT currentEditorChanged(editor);
    };
    connect(editor, &QsciScintilla::modificationChanged, this, refresh);
    connect(editor, &EditorTab::filePathChanged, this, refresh);
    connect(editor, &EditorTab::saved, this, &EditorTabs::fileSaved);
    connect(editor, &EditorTab::diskStateChanged, this, refresh);
}

void EditorTabs::updateTabText(EditorTab *editor)
{
    const int index = indexOf(editor);
    if (index < 0)
        return;
    // « & » doublé : sinon QTabBar en ferait un raccourci clavier.
    QString text = editor->displayName().replace(QLatin1Char('&'), QStringLiteral("&&"));
    if (editor->isModified() && (!m_autoSaved || editor->diskState() != EditorTab::DiskState::Synced))
        text += QStringLiteral(" ●");
    if (editor->diskState() == EditorTab::DiskState::Removed)
        text += tr(" (supprimé)");
    setTabText(index, text);
    setTabToolTip(index, ToolTip::plain(editor->isUntitled() ? editor->displayName()
                                                             : QDir::toNativeSeparators(editor->filePath())));
}

bool EditorTabs::save(EditorTab *editor)
{
    if (!editor)
        return false;
    if (editor->isUntitled())
        return saveAs(editor);
    QString error;
    if (!editor->save(&error)) {
        Q_EMIT errorOccurred(tr("Enregistrement impossible"),
                             tr("Impossible d'enregistrer %1 :\n%2").arg(editor->filePath(), error));
        return false;
    }
    return true;
}

bool EditorTabs::saveAs(EditorTab *editor)
{
    if (!editor)
        return false;
    const QString path = m_askPath(editor);
    if (path.isEmpty())
        return false;
    // Le fichier est peut-être déjà ouvert dans un autre onglet : on refuse plutôt que
    // d'avoir deux onglets sur le même fichier.
    const QString wanted = EditorTab::normalizedPath(path);
    const QList<EditorTab *> all = m_allEditors();
    const bool taken = std::any_of(all.cbegin(), all.cend(), [&](const EditorTab *e) {
        return e != editor && !e->isUntitled() && e->filePath() == wanted;
    });
    if (taken) {
        Q_EMIT errorOccurred(tr("Enregistrement impossible"),
                             tr("%1 est déjà ouvert dans un autre onglet.").arg(path));
        return false;
    }
    QString error;
    if (!editor->saveAs(path, &error)) {
        Q_EMIT errorOccurred(tr("Enregistrement impossible"),
                             tr("Impossible d'enregistrer %1 :\n%2").arg(path, error));
        return false;
    }
    return true;
}

bool EditorTabs::confirmClose(EditorTab *editor)
{
    Q_EMIT editorClosing(editor);
    if (!editor->isModified())
        return true;
    setCurrentWidget(editor);   // montrer le fichier dont on parle
    switch (m_askClose(editor)) {
    case CloseChoice::Save:
        return save(editor);
    case CloseChoice::Discard:
        return true;
    case CloseChoice::Cancel:
        break;
    }
    return false;
}

bool EditorTabs::closeTab(int index)
{
    EditorTab *editor = editorAt(index);
    if (!editor || !confirmClose(editor))
        return false;
    // QScintilla garde la touche Tab : Qt ne sait donc pas passer le curseur à l'onglet suivant.
    const QWidget *focus = window()->focusWidget();
    const bool hadFocus = focus && (focus == editor || editor->isAncestorOf(focus));
    removeTab(indexOf(editor));
    editor->deleteLater();   // currentChanged(-1) signale déjà le dernier onglet fermé
    if (EditorTab *next = currentEditor(); hadFocus && next)
        next->setFocus(Qt::OtherFocusReason);
    return true;
}

bool EditorTabs::closeCurrentTab()
{
    return closeTab(currentIndex());
}

bool EditorTabs::confirmCloseAll()
{
    for (EditorTab *e : editors()) {
        if (!confirmClose(e))
            return false;
    }
    return true;
}

EditorTabs::CloseChoice EditorTabs::defaultAskClose(EditorTab *editor)
{
    const auto answer = QMessageBox::question(
        this, tr("Fichier modifié"),
        tr("%1 a été modifié.\nEnregistrer les modifications ?").arg(editor->displayName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save)
        return CloseChoice::Save;
    if (answer == QMessageBox::Discard)
        return CloseChoice::Discard;
    return CloseChoice::Cancel;
}

QString EditorTabs::defaultAskPath(EditorTab *editor)
{
    const QString start = editor->isUntitled() ? m_defaultDir : editor->filePath();
    return QFileDialog::getSaveFileName(this, tr("Enregistrer sous"), start);
}

void EditorTabs::showNextTab()
{
    if (count() > 1)
        setCurrentIndex((currentIndex() + 1) % count());
}

void EditorTabs::showPreviousTab()
{
    if (count() > 1)
        setCurrentIndex((currentIndex() + count() - 1) % count());
}

QList<EditorTab *> EditorTabs::recentEditors() const
{
    QList<EditorTab *> list;
    for (const QPointer<EditorTab> &e : m_recent)
        if (e && indexOf(e) >= 0)   // onglet fermé : retiré de la liste
            list << e.data();
    return list;
}

void EditorTabs::markUsed(EditorTab *editor)
{
    m_recent.removeIf([editor](const QPointer<EditorTab> &e) { return !e || e == editor; });
    if (editor)
        m_recent.prepend(editor);
}

void EditorTabs::showNextRecentTab()
{
    showRecentTab(1);
}

void EditorTabs::showPreviousRecentTab()
{
    showRecentTab(-1);
}

void EditorTabs::showRecentTab(int step)
{
    if (m_cyclePos < 0) {
        m_cycle = recentEditors();
        if (m_cycle.size() < 2)
            return;
        m_cyclePos = 0;
        qApp->installEventFilter(this);
    }
    m_cycle.removeIf([this](EditorTab *e) { return indexOf(e) < 0; });
    if (m_cycle.isEmpty()) {
        endRecentCycle();
        return;
    }
    const auto n = m_cycle.size();
    m_cyclePos = int((m_cyclePos + step + n) % n);
    setCurrentWidget(m_cycle.at(m_cyclePos));
}

void EditorTabs::endRecentCycle()
{
    if (m_cyclePos < 0)
        return;
    m_cyclePos = -1;
    m_cycle.clear();
    qApp->removeEventFilter(this);
    markUsed(currentEditor());
}

bool EditorTabs::eventFilter(QObject *watched, QEvent *event)
{
    // Fin du parcours : ctrl relâché, ou touche relâchée sans modificateur (raccourci
    // reconfiguré sans ctrl, ex. f6).
    if (m_cyclePos >= 0 && event->type() == QEvent::KeyRelease) {
        const auto *key = static_cast<QKeyEvent *>(event);
        const bool modifierKey = key->key() == Qt::Key_Shift || key->key() == Qt::Key_Alt
                                 || key->key() == Qt::Key_Meta;
        if (!key->isAutoRepeat()
            && (key->key() == Qt::Key_Control || (!modifierKey && key->modifiers() == Qt::NoModifier)))
            endRecentCycle();
    }
    return QTabWidget::eventFilter(watched, event);
}
