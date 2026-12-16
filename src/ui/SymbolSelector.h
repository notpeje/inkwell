#pragma once

// ctrl-r (symbols-view de Pulsar) : fonctions et classes du fichier courant (SymbolList),
// dans l'ordre du fichier, filtrées en tapant ; entrée place le curseur sur le nom.

#include "editor/SymbolList.h"
#include "ui/FuzzyPopup.h"

#include <QPointer>

class EditorTab;

class SymbolSelector : public FuzzyPopup
{
    Q_OBJECT

public:
    explicit SymbolSelector(QWidget *window);

    // Ouvre la popup pour cet éditeur ; déjà ouverte : la ferme.
    void toggle(EditorTab *editor);

protected:
    void accept(int item) override;

private:
    QPointer<EditorTab> m_editor;
    QList<SymbolList::Symbol> m_symbols;
};
