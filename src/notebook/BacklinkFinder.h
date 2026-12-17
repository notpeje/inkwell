#pragma once

// Rétroliens, à la demande : les notes qui ont un lien vers celle-ci, avec la ligne du lien.
// Entrée ouvre la note à cette ligne.

#include "ui/FuzzyPopup.h"

class EditorTabs;
class NoteIndex;

class BacklinkFinder : public FuzzyPopup
{
    Q_OBJECT

public:
    // tabs, index : non propriétaires.
    BacklinkFinder(EditorTabs *tabs, const NoteIndex *index, QWidget *window);

    // Liens vers ce fichier (chemin absolu) ; déjà ouverte : la ferme.
    void toggle(const QString &path);

protected:
    void accept(int item) override;

private:
    struct Place
    {
        QString path;
        int line = 0;
    };
    EditorTabs *m_tabs;
    const NoteIndex *m_index;
    QList<Place> m_places;
};
