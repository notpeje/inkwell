#pragma once

// Couleur des noms de l'arborescence d'après l'état Git (comme dans Pulsar) : modifié,
// nouveau ou non suivi, en conflit, ignoré. Un dossier prend la couleur la plus forte de
// son contenu (sauf « ignoré », qui ne remonte pas) ; un dossier non suivi ou ignoré
// (`dir/` dans git status) colore tout ce qu'il contient.
//
// Posé entre le QFileSystemModel et FileTree : seul Qt::ForegroundRole change. L'état
// vient de GitRepository (aucune commande lancée ici) ; à chaque changement, seules les
// lignes déjà chargées dont la couleur change sont signalées.

#include "editor/Theme.h"
#include "git/GitRepository.h"

#include <QHash>
#include <QIdentityProxyModel>
#include <QPointer>

class GitStatusProxy : public QIdentityProxyModel
{
    Q_OBJECT

public:
    // Ordre croissant de priorité (couleur d'un dossier : la plus forte de son contenu).
    enum class Kind { None, Ignored, Added, Modified, Conflict };

    explicit GitStatusProxy(QObject *parent = nullptr);

    // Codes XY de git status → état affiché.
    static Kind kindFor(const GitRepository::FileStatus &status);

    void setRepository(GitRepository *repository);
    // Racine de l'arborescence : sert à retrouver les chemins du dépôt quand le projet est
    // ouvert par un lien symbolique (git donne la racine réelle).
    void setRootPath(const QString &path);
    void setTheme(const Theme &theme);

    // État d'un chemin absolu (fichier ou dossier).
    Kind kindOf(const QString &path) const;
    QColor colorFor(Kind kind) const;

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

private:
    struct State
    {
        QHash<QString, Kind> paths;     // fichiers et dossiers nommés, dossiers parents
        QHash<QString, Kind> subtrees;  // dossiers non suivis ou ignorés : tout leur contenu
    };

    void rebuild();
    State buildState() const;
    static Kind kindIn(const State &state, const QString &path);
    // Lignes chargées sous parent dont la couleur diffère entre old et m_state.
    void notifyChanges(const State &old, const QModelIndex &parent);
    // Racine du dépôt vue depuis le chemin de l'arborescence.
    QString repositoryBase() const;

    QPointer<GitRepository> m_repository;
    QString m_rootPath;
    State m_state;
    QColor m_added, m_modified, m_conflict, m_ignored;
};
