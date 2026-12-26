#pragma once

// Onglets ouverts de chaque projet, gardés d'un lancement à l'autre (sessions.json dans le
// dossier d'état, lisible par l'utilisateur seul) : chemins et curseurs, jamais le contenu.

#include <QList>
#include <QString>

class SessionStore
{
public:
    struct File
    {
        QString path;
        int line = 0;     // depuis 0
        int column = 0;
        bool right = false;    // colonne de droite
        bool operator==(const File &) const = default;
    };

    struct Session
    {
        QString project;       // dossier ; vide : aucun projet
        QList<File> files;     // dans l'ordre des onglets, la colonne de gauche d'abord
        int current = -1;      // onglet courant de la colonne active
        int other = -1;        // onglet courant de l'autre colonne
        bool operator==(const Session &) const = default;
    };

    static constexpr int MaxProjects = 50;   // les plus récents

    explicit SessionStore(const QString &stateDir);

    QString path() const { return m_path; }
    // Dossier d'état : $XDG_STATE_HOME/inkwell, sinon ~/.local/state/inkwell.
    static QString defaultStateDir();

    // Session d'un projet (vide s'il est inconnu), et dernière enregistrée. Fichier absent
    // ou illisible : rien.
    Session session(const QString &project) const;
    Session last() const;
    // Enregistre la session en tête ; le fichier est relu avant (autres fenêtres).
    bool save(const Session &session) const;

private:
    QList<Session> load() const;

    QString m_path;
};
