#include "notebook/TodoTab.h"

#include "editor/EditorTab.h"
#include "notebook/TodoList.h"
#include "notebook/TodoPage.h"

TodoTab::TodoTab(EditorTab *editor)
    : PageTab(editor)
    , m_page(new TodoPage(editor))
{
    connect(m_page->list(), &TodoList::changed, this, &TodoTab::pageChanged);
    install(m_page, m_page);
}

bool TodoTab::supports(const QString &path)
{
    return path.endsWith(suffix(), Qt::CaseInsensitive);
}

TodoTab *TodoTab::of(const EditorTab *editor)
{
    return qobject_cast<TodoTab *>(PageTab::of(editor));
}

void TodoTab::setTheme(const Theme &theme)
{
    m_page->setTheme(theme);
}

bool TodoTab::runCommand(const QString &id)
{
    return m_page->runCommand(id);
}

QByteArray TodoTab::toJson() const
{
    return m_page->list()->toJson();
}

bool TodoTab::fromJson(const QByteArray &json, QString *error)
{
    return m_page->list()->fromJson(json, error);
}

QString TodoTab::unreadable(const QString &error) const
{
    return tr("Liste de tâches illisible, montrée comme texte : %1").arg(error);
}
