#include "notebook/TodoTab.h"

#include "editor/EditorTab.h"
#include "notebook/TodoList.h"
#include "notebook/TodoPage.h"

#include <QApplication>
#include <QEvent>
#include <QScopedValueRollback>
#include <QTimer>

TodoTab::TodoTab(EditorTab *editor)
    : QObject(editor)
    , m_editor(editor)
    , m_page(new TodoPage(editor))
    , m_readTimer(new QTimer(this))
    , m_writeTimer(new QTimer(this))
{
    m_readTimer->setSingleShot(true);
    m_writeTimer->setSingleShot(true);
    m_writeTimer->setInterval(Delay);
    connect(m_readTimer, &QTimer::timeout, this, &TodoTab::read);
    connect(m_writeTimer, &QTimer::timeout, this, &TodoTab::write);
    connect(m_page->list(), &TodoList::changed, this, [this] {
        if (!m_syncing)
            m_writeTimer->start();
    });
    // Texte changé par un autre chemin : fichier relu, copie de secours. Au tour suivant, un
    // remplacement passant par un texte intermédiaire.
    connect(m_editor, &QsciScintilla::textChanged, this, [this] {
        if (!m_syncing)
            m_readTimer->start();
    });
    m_editor->installEventFilter(this);
    m_page->setGeometry(m_editor->rect());
    m_page->hide();
    read();
}

void TodoTab::remove()
{
    sync();
    m_page->list()->disconnect(this);
    m_editor->setTextHidden(false);
    m_editor->setFocusProxy(nullptr);
    delete m_page;
    delete this;
}

bool TodoTab::supports(const QString &path)
{
    return path.endsWith(suffix(), Qt::CaseInsensitive);
}

TodoTab *TodoTab::of(const EditorTab *editor)
{
    return editor ? editor->findChild<TodoTab *>(Qt::FindDirectChildrenOnly) : nullptr;
}

bool TodoTab::isActive() const
{
    return m_editor->isTextHidden();
}

void TodoTab::setTheme(const Theme &theme)
{
    m_page->setTheme(theme);
}

void TodoTab::setActive(bool active)
{
    const bool changed = active != isActive();
    const bool focused = m_editor->hasFocus() || m_page->isAncestorOf(QApplication::focusWidget());
    m_editor->setTextHidden(active);
    m_editor->setFocusProxy(active ? m_page : nullptr);
    m_page->setVisible(active);
    if (active)
        m_page->raise();
    if (focused)
        m_editor->setFocus();
    if (changed)
        Q_EMIT activeChanged();
}

void TodoTab::read()
{
    m_readTimer->stop();
    m_writeTimer->stop();
    const QScopedValueRollback<bool> guard(m_syncing, true);
    const QByteArray json = m_editor->text().toUtf8();
    if (isActive() && m_page->list()->toJson() == json)
        return;
    QString error;
    if (!m_page->list()->fromJson(json, &error)) {
        setActive(false);
        Q_EMIT message(tr("Liste de tâches illisible, montrée comme texte : %1").arg(error));
        return;
    }
    setActive(true);
}

void TodoTab::write()
{
    m_writeTimer->stop();
    // Liste pas encore relue : le texte, plus récent, l'emporte.
    if (!isActive() || m_readTimer->isActive())
        return;
    const QScopedValueRollback<bool> guard(m_syncing, true);
    const QString json = QString::fromUtf8(m_page->list()->toJson());
    if (json != m_editor->text())
        m_editor->restoreText(json, m_editor->encoding());
}

void TodoTab::sync()
{
    if (isActive() && m_writeTimer->isActive())   // sinon une liste seulement regardée serait réécrite
        write();
}

bool TodoTab::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_editor && event->type() == QEvent::Resize)
        m_page->setGeometry(m_editor->rect());
    return QObject::eventFilter(watched, event);
}
