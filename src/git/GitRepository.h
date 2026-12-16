#pragma once

// Dépôt Git du projet ouvert, lu avec la commande git (QProcess, sans bloquer) :
// branche, amont, avance / retard, et état de chaque fichier. Sert à la barre d'état,
// et plus tard à la décoration de l'arborescence (même résultat, sans autre commande).
//
// Une seule commande à la fois : `git --no-optional-locks status --porcelain=v2 --branch
// --ignored=matching -z` (ignorés : le dossier seul, `build/`, pas son contenu)
// (sans verrou : rien n'est écrit dans .git, donc pas de boucle avec la surveillance).
// Relue, regroupée sur 300 ms, quand HEAD, l'index ou le dossier .git changent, et à la
// demande (fichier enregistré, fenêtre réactivée). git absent ou dossier hors dépôt :
// état vide, rien d'autre n'est lancé.

#include "git/GitCommand.h"

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QTimer>

class GitRepository : public QObject
{
    Q_OBJECT

public:
    // Codes XY de git status : index puis arbre de travail (« . » : inchangé,
    // « ? » : non suivi, « ! » : ignoré, « U » : conflit…).
    struct FileStatus
    {
        char index = '.';
        char worktree = '.';
        bool operator==(const FileStatus &) const = default;
    };

    struct Status
    {
        QString branch;      // vide si HEAD détaché
        QString oid;         // commit de HEAD ; vide avant le premier commit
        QString upstream;    // vide sans branche amont
        int ahead = 0;
        int behind = 0;
        QHash<QString, FileStatus> files;   // chemins relatifs à la racine du dépôt
        bool operator==(const Status &) const = default;
    };

    explicit GitRepository(QObject *parent = nullptr);

    // Sortie de `git status --porcelain=v2 --branch -z`.
    static Status parse(const QByteArray &output);
    // Programme git trouvé dans le PATH ; vide s'il n'y en a pas.
    static QString gitProgram();

    // Dossier du projet : cherche le dépôt qui le contient, puis lit son état.
    void setRoot(const QString &dir);
    QString root() const { return m_root; }
    // Racine du dépôt et dossier .git ; vides hors dépôt (ou tant que ce n'est pas su).
    QString topLevel() const { return m_topLevel; }
    QString gitDir() const { return m_gitDir; }
    bool isRepository() const { return !m_topLevel.isEmpty(); }
    const Status &status() const { return m_status; }
    // État lu au moins une fois depuis que le dépôt est connu.
    bool hasStatus() const { return m_statusRead; }
    // Nom à afficher : branche, sinon début du commit (HEAD détaché).
    QString headName() const;

    // Relecture regroupée (300 ms) ; sans effet hors dépôt.
    void refresh();

Q_SIGNALS:
    // Dépôt trouvé ou perdu, ou état changé.
    void changed();
    // État relu, même inchangé : un fichier déjà modifié a pu changer encore.
    void refreshed();

private:
    using Handler = void (GitRepository::*)(const GitCommand::Result &);

    // Commande git dans dir ; done appelé à la fin (ou si git ne démarre pas).
    void run(const QString &dir, const QStringList &args, Handler done);
    void startLocate();
    void onLocateFinished(const GitCommand::Result &result);
    void startStatus();
    void onStatusFinished(const GitCommand::Result &result);
    void watchGitDir();
    void reset();

    QString m_root;
    QString m_topLevel;
    QString m_gitDir;
    Status m_status;
    bool m_statusRead = false;   // m_status lu au moins une fois pour ce dépôt
    GitCommand m_command;            // une seule commande à la fois
    Handler m_done = nullptr;        // traitement du résultat de la commande en cours
    bool m_pending = false;          // relecture demandée pendant une commande
    QTimer m_refreshTimer;
    QFileSystemWatcher m_watcher;
};
