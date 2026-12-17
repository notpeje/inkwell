#include "notebook/BacklinkFinder.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/NoteIndex.h"
#include "project/FileSearch.h"

#include <QLineEdit>

BacklinkFinder::BacklinkFinder(EditorTabs *tabs, const NoteIndex *index, QWidget *window)
    : FuzzyPopup(window)
    , m_tabs(tabs)
    , m_index(index)
{
    field()->setPlaceholderText(tr("Notes qui mènent ici"));
}

void BacklinkFinder::toggle(const QString &path)
{
    if (isOpen()) {
        dismiss();
        return;
    }
    const QString file = m_index->relative(path);
    m_places.clear();
    QList<Item> items;
    for (const QString &note : m_index->backlinks(file)) {
        const QString source = m_index->absolute(note);
        const EditorTab *editor = m_tabs->findEditor(source);
        QString text;
        if (editor)
            text = editor->text();
        else
            FileSearch::readText(source, &text);
        int lastLine = -1;
        for (const WikiLinks::Link &link : WikiLinks::parse(text)) {
            const int line = int(QStringView(text).left(link.start).count(QLatin1Char('\n')));
            if (line == lastLine || m_index->resolve(link.target, note) != file)
                continue;
            lastLine = line;
            m_places << Place{source, line};
            items << Item{m_index->linkText(note), text.section(QLatin1Char('\n'), line, line).trimmed().left(200), {}};
        }
    }
    setStatus(items.isEmpty() ? tr("Aucune note ne mène ici") : QString());
    setItems(items);
    popup();
}

void BacklinkFinder::accept(int item)
{
    if (item < 0 || item >= m_places.size())
        return;
    if (EditorTab *editor = m_tabs->openFile(m_places.at(item).path))
        editor->goTo(m_places.at(item).line);
}
