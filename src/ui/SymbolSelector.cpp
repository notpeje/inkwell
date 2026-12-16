#include "ui/SymbolSelector.h"

#include "editor/EditorTab.h"

#include <QLineEdit>

SymbolSelector::SymbolSelector(QWidget *window)
    : FuzzyPopup(window)
{
    field()->setPlaceholderText(tr("Fonction ou classe du fichier"));
}

void SymbolSelector::toggle(EditorTab *editor)
{
    if (isOpen()) {
        dismiss();
        return;
    }
    if (!editor)
        return;
    m_editor = editor;
    m_symbols = SymbolList::parse(editor->language(), editor->text());
    QList<Item> items;
    for (const SymbolList::Symbol &s : std::as_const(m_symbols))
        items << Item{s.name, s.container, QString::number(s.line + 1)};
    setStatus(items.isEmpty() ? tr("Aucune fonction ni classe dans ce fichier") : QString());
    setItems(items);
    popup();
}

void SymbolSelector::accept(int item)
{
    if (m_editor && item >= 0 && item < m_symbols.size())
        m_editor->goTo(m_symbols.at(item).line, m_symbols.at(item).column);
}
