#include "editor/EditorColumns.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "ui/AppStyle.h"

#include <QApplication>
#include <QSplitter>
#include <QTabBar>

EditorColumns::EditorColumns(EditorTabs *only, QObject *parent)
    : QObject(parent)
{
    addColumn(only);
    m_active = only;
}

EditorColumns::EditorColumns(QSplitter *splitter, QObject *parent)
    : QObject(parent)
    , m_splitter(splitter)
{
    auto *tabs = new EditorTabs(splitter);
    tabs->setMinimumWidth(MinWidth);
    splitter->addWidget(tabs);
    addColumn(tabs);
    m_active = tabs;
    connect(qApp, &QApplication::focusChanged, this, &EditorColumns::onFocusChanged);
}

void EditorColumns::addColumn(EditorTabs *tabs)
{
    m_columns << tabs;
    tabs->setAllEditors([this] { return editors(); });
    connect(tabs, &EditorTabs::currentEditorChanged, this,
            [this, tabs](EditorTab *editor) { onCurrentChanged(tabs, editor); });
    connect(tabs, &EditorTabs::editorOpened, this, &EditorColumns::editorOpened);
    connect(tabs, &EditorTabs::fileSaved, this, &EditorColumns::fileSaved);
    connect(tabs, &EditorTabs::errorOccurred, this, &EditorColumns::errorOccurred);
    if (m_splitter) {
        // Clic sur un onglet, même déjà courant : le curseur va dans cette colonne.
        connect(tabs, &QTabWidget::tabBarClicked, this, [this, tabs](int index) {
            if (index >= 0 && right())
                focusColumn(tabs);
        });
    }
}

EditorTabs *EditorColumns::ensureRight()
{
    if (m_columns.size() < 2) {
        auto *tabs = new EditorTabs(m_splitter);
        tabs->setMinimumWidth(MinWidth);
        tabs->hide();   // sinon montrée par addWidget
        m_splitter->addWidget(tabs);
        tabs->copySettings(*left());
        addColumn(tabs);
        Q_EMIT columnAdded(tabs);
    }
    return m_columns.last();
}

EditorTabs *EditorColumns::right() const
{
    return m_columns.size() > 1 && !m_columns.last()->isHidden() ? m_columns.last() : nullptr;
}

EditorTabs *EditorColumns::columnOf(const EditorTab *editor) const
{
    for (EditorTabs *tabs : m_columns) {
        if (editor && tabs->indexOf(editor) >= 0)
            return tabs;
    }
    return nullptr;
}

bool EditorColumns::isOnRight(const QString &path) const
{
    return right() && right()->findEditor(path);
}

QList<EditorTab *> EditorColumns::editors() const
{
    QList<EditorTab *> all;
    for (const EditorTabs *tabs : m_columns)
        all << tabs->editors();
    return all;
}

QList<EditorTab *> EditorColumns::shownEditors() const
{
    QList<EditorTab *> shown;
    if (EditorTab *editor = currentEditor())
        shown << editor;
    for (const EditorTabs *tabs : m_columns) {
        if (EditorTab *editor = tabs->currentEditor(); editor && tabs != m_active)
            shown << editor;
    }
    return shown;
}

EditorTab *EditorColumns::currentEditor() const
{
    return m_active->currentEditor();
}

EditorTab *EditorColumns::findEditor(const QString &path) const
{
    for (const EditorTabs *tabs : m_columns) {
        if (EditorTab *editor = tabs->findEditor(path))
            return editor;
    }
    return nullptr;
}

QList<EditorTab *> EditorColumns::recentEditors() const
{
    QList<EditorTab *> recent = m_active->recentEditors();
    for (const EditorTabs *tabs : m_columns) {
        if (tabs != m_active)
            recent << tabs->recentEditors();
    }
    return recent;
}

EditorTab *EditorColumns::openFile(const QString &path)
{
    EditorTabs *tabs = columnOf(findEditor(path));
    EditorTab *editor = (tabs ? tabs : m_active)->openFile(path);
    if (editor && tabs)
        activate(tabs);
    return editor;
}

EditorTab *EditorColumns::openRecovered(const QString &path, const QString &text, TextEncoding::Id encoding)
{
    EditorTabs *tabs = path.isEmpty() ? nullptr : columnOf(findEditor(path));
    EditorTab *editor = (tabs ? tabs : m_active)->openRecovered(path, text, encoding);
    if (tabs)
        activate(tabs);
    return editor;
}

EditorTab *EditorColumns::openBeside(const QString &path)
{
    EditorTab *editor = findEditor(path);
    const qsizetype count = editors().size();
    if (!m_splitter || count == 0 || (editor && count == 1)) {
        editor = openFile(path);
    } else if (editor) {
        moveTo(editor, columnOf(editor) == right() ? left() : ensureRight());
    } else {
        // Chargé dans la colonne encore cachée : un fichier illisible n'en montre pas une vide.
        EditorTabs *target = ensureRight();
        editor = target->openFile(path);
        if (editor)
            activate(target);
    }
    if (editor)
        editor->setFocus(Qt::OtherFocusReason);
    return editor;
}

void EditorColumns::moveTo(EditorTab *editor, EditorTabs *target)
{
    EditorTabs *source = columnOf(editor);
    m_moving = true;
    source->releaseEditor(editor);
    target->adoptEditor(editor);
    m_moving = false;
    if (source->count() == 0)
        collapse(source);
    activate(target);
    // Déjà active après collapse, ou restée active : l'éditeur courant a pourtant changé.
    Q_EMIT currentEditorChanged(currentEditor());
    Q_EMIT shownEditorsChanged();
}

void EditorColumns::show(EditorTab *editor)
{
    if (EditorTabs *tabs = columnOf(editor)) {
        tabs->setCurrentWidget(editor);
        activate(tabs);
    }
}

bool EditorColumns::save(EditorTab *editor)
{
    EditorTabs *tabs = columnOf(editor);
    return tabs && tabs->save(editor);
}

bool EditorColumns::close(EditorTab *editor)
{
    EditorTabs *tabs = columnOf(editor);
    return tabs && tabs->closeTab(tabs->indexOf(editor));
}

bool EditorColumns::confirmCloseAll()
{
    for (EditorTabs *tabs : std::as_const(m_columns)) {
        if (!tabs->confirmCloseAll())
            return false;
    }
    return true;
}

void EditorColumns::focusLeft()
{
    if (right())
        focusColumn(left());
}

void EditorColumns::focusRight()
{
    if (right())
        focusColumn(right());
}

void EditorColumns::focusColumn(EditorTabs *tabs)
{
    activate(tabs);
    if (EditorTab *editor = tabs->currentEditor())
        editor->setFocus(Qt::ShortcutFocusReason);
}

void EditorColumns::activate(EditorTabs *tabs)
{
    EditorTabs *before = m_active;
    m_active = tabs;
    if (tabs->isHidden() && tabs->count() > 0 && tabs != left()) {
        tabs->show();
        const int half = (m_splitter->width() - m_splitter->handleWidth()) / 2;
        m_splitter->setSizes({half, half});
    }
    updateDimming();
    if (before == tabs)
        return;
    // Le curseur ne reste pas dans la colonne qu'on quitte.
    if (EditorTab *editor = tabs->currentEditor(); editor && before->isAncestorOf(before->window()->focusWidget()))
        editor->setFocus(Qt::OtherFocusReason);
    Q_EMIT currentEditorChanged(currentEditor());
    Q_EMIT shownEditorsChanged();
}

void EditorColumns::onCurrentChanged(EditorTabs *tabs, EditorTab *editor)
{
    if (m_moving)
        return;
    if (!editor && tabs->count() == 0 && m_columns.size() > 1 && right()) {
        collapse(tabs);
        return;
    }
    if (tabs == m_active)
        Q_EMIT currentEditorChanged(editor);
    Q_EMIT shownEditorsChanged();
}

void EditorColumns::collapse(EditorTabs *empty)
{
    EditorTabs *other = empty == m_columns.first() ? m_columns.last() : m_columns.first();
    const QWidget *focus = empty->window()->focusWidget();
    const bool hadFocus = empty == m_active && (!focus || !focus->isVisible() || empty == focus || empty->isAncestorOf(focus));
    if (empty == m_columns.first()) {
        m_columns.swapItemsAt(0, 1);
        m_splitter->addWidget(empty);   // déplacée à la fin
        empty->setLeadingWidget(nullptr);
        other->setLeadingWidget(m_leading);
    }
    const bool changed = m_active != other;
    m_active = other;
    empty->hide();
    updateDimming();
    if (EditorTab *editor = other->currentEditor(); editor && hadFocus)
        editor->setFocus(Qt::OtherFocusReason);
    if (changed)
        Q_EMIT currentEditorChanged(currentEditor());
    Q_EMIT shownEditorsChanged();
}

void EditorColumns::onFocusChanged(const QWidget *old, const QWidget *now)
{
    if (m_moving || !now || !right())
        return;
    for (EditorTabs *tabs : std::as_const(m_columns)) {
        if (tabs == m_active || !tabs->isAncestorOf(now))
            continue;
        // Page qui se cache avec le focus : Qt le donne au widget suivant, au hasard des
        // colonnes. Ce n'est pas un choix de l'utilisateur, le curseur revient à l'active.
        if (EditorTab *editor = currentEditor(); editor && old && !old->isVisible())
            editor->setFocus(Qt::OtherFocusReason);
        else
            activate(tabs);
        return;
    }
}

void EditorColumns::updateDimming()
{
    const bool two = right() != nullptr;
    for (EditorTabs *tabs : std::as_const(m_columns))
        AppStyle::setTabsDimmed(tabs->tabBar(), two && tabs != m_active);
}

void EditorColumns::applySettings(const EditorSettings &settings, const Theme &theme)
{
    for (EditorTabs *tabs : std::as_const(m_columns))
        tabs->applySettings(settings, theme);
}

void EditorColumns::setReservedKeys(const QList<QKeySequence> &keys)
{
    for (EditorTabs *tabs : std::as_const(m_columns))
        tabs->setReservedKeys(keys);
}

void EditorColumns::setSnippetLibrary(const SnippetLibrary *library)
{
    for (EditorTabs *tabs : std::as_const(m_columns))
        tabs->setSnippetLibrary(library);
}

void EditorColumns::setContextActions(const QList<QAction *> &actions)
{
    for (EditorTabs *tabs : std::as_const(m_columns))
        tabs->setContextActions(actions);
}

void EditorColumns::setDefaultDir(const QString &dir)
{
    for (EditorTabs *tabs : std::as_const(m_columns))
        tabs->setDefaultDir(dir);
}

void EditorColumns::setLeadingWidget(QWidget *widget)
{
    m_leading = widget;
    left()->setLeadingWidget(widget);
}
