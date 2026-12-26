#pragma once

// ctrl-p : trouver un fichier du projet par recherche floue, comme le fuzzy-finder de Pulsar ;
// ctrl-b : la même popup limitée aux onglets ouverts.
//
// Fichiers du projet : ProjectIndex, reparcouru en fond à chaque ouverture (la liste
// précédente reste affichée en attendant). Motif vide : onglets récents d'abord, puis le
// projet dans l'ordre des chemins. Le score porte sur le chemin relatif, avec un bonus quand
// tout est dans le nom du fichier. « nom:42 » ouvre le fichier à la ligne 42.

#include "ui/FuzzyPopup.h"

#include <QPointer>
#include <QStringList>

#include <utility>

class EditorTab;
class EditorColumns;
class ProjectIndex;

class FileFinder : public FuzzyPopup
{
    Q_OBJECT

public:
    enum class Source { Project, OpenFiles };

    FileFinder(EditorColumns *columns, ProjectIndex *index, QWidget *window);

    // Ouvre la popup sur cette source ; déjà ouverte sur la même source : la ferme.
    void toggle(Source source);
    Source source() const { return m_source; }

    // « src/main.cpp:42 » → (« src/main.cpp », 42) ; pas de numéro : (texte, 0).
    static std::pair<QString, int> splitLine(const QString &query);

protected:
    QList<Row> filter(const QString &query) const override;
    void accept(int item) override;

private:
    // Éléments recalculés depuis les onglets et l'index.
    void reload();
    void updateStatus();

    EditorColumns *m_columns;        // non propriétaires (la fenêtre possède tout)
    ProjectIndex *m_index;
    Source m_source = Source::Project;
    // Par élément : chemin absolu (vide : onglet sans titre) et onglet s'il est ouvert.
    QStringList m_paths;
    QList<QPointer<EditorTab>> m_editors;
};
