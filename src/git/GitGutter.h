#pragma once

// Changements de l'onglet courant d'une colonne par rapport à l'index Git, montrés dans sa marge
// (EditorTab::setChanges) : lignes ajoutées, modifiées, supprimées.
//
// La version de l'index est lue par `git cat-file blob :0:chemin` (objet brut : ni filtre ni
// textconv) quand l'onglet ou l'index change ; la comparaison (LineDiff) suit la frappe.
// Fichier non suivi, binaire ou trop gros : pas de marques.

#include "git/GitCommand.h"
#include "git/LineDiff.h"

#include <QObject>
#include <QPointer>
#include <QStringList>

class EditorTab;
class EditorTabs;
class GitRepository;
class QTimer;

class GitGutter : public QObject
{
    Q_OBJECT

public:
    static constexpr int MaxTextSize = 2 * 1024 * 1024;

    explicit GitGutter(EditorTabs *tabs, QObject *parent = nullptr);

    void setRepository(GitRepository *repository);

    // Curseur au changement suivant (1) ou précédent (-1), en boucle ; false : aucun.
    bool goToChange(int step);
    // Rend au bloc sous le curseur son texte de l'index, en une seule annulation ; false : aucun.
    bool revertHunk();

private:
    void onCurrentChanged(EditorTab *editor);
    // Relit la version de l'index si l'onglet ou l'index a changé.
    void reload();
    void onBlob(const GitCommand::Result &result);
    void compare();

    QPointer<GitRepository> m_repository;
    QPointer<EditorTab> m_editor;
    GitCommand m_command;
    QTimer *m_timer;
    QString m_key;             // chemin et état de l'index de la version lue
    bool m_hasBase = false;
    QStringList m_base;        // lignes de la version de l'index
};
