#pragma once

// Modèles de notes : les notes du dossier « Modèles » du cahier, modifiables comme les autres.
//
// Remplacés à la création : {{titre}}, {{date}} (2026-12-17), {{heure}} (17:30) ; {{curseur}}
// disparaît et donne la place du curseur. La propriété « dossier: » de l'en-tête dit où ranger
// la note ; elle n'est pas recopiée. Le reste est gardé tel quel. Ces mots valent dans toutes les
// langues d'Inkwell (NotebookNames).

#include <QCoreApplication>
#include <QDateTime>
#include <QString>
#include <QStringList>

class NoteTemplates
{
    Q_DECLARE_TR_FUNCTIONS(NoteTemplates)

public:
    struct Note
    {
        QString text;
        QString folder;          // relatif au cahier ; vide : pas de dossier imposé
        int line = -1;           // place du curseur ; -1 : non précisée
        int column = 0;
    };

    static constexpr qint64 MaxSize = 1024 * 1024;

    explicit NoteTemplates(const QString &notebook) : m_notebook(notebook) {}

    // Dossier des modèles, dans le cahier.
    QString dir() const;
    // Crée les modèles fournis (Contact, Projet), une seule fois par cahier : supprimés ou
    // modifiés ensuite, ils ne reviennent pas. marker : fichier qui le retient.
    void installDefaults(const QString &marker) const;
    // Noms des modèles, sans « .md », par ordre alphabétique.
    QStringList names() const;
    // Note tirée d'un modèle ; faux s'il est illisible.
    bool instantiate(const QString &name, const QString &title, const QDateTime &now, Note *note) const;

    // Modèle dont l'en-tête porte ce « type: » ; name vide : aucun.
    struct Type
    {
        QString name;
        QStringList keys;        // ses propriétés, dans l'ordre
    };
    Type forType(const QString &type) const;
    // Texte brut d'un modèle (« {{…}} » non remplacés), sans sa ligne « dossier: », pour
    // le montrer à l'IA ; vide s'il est illisible.
    QString templateText(const QString &name) const;
    // Modèle dont la ligne « dossier: » range ses notes dans folder (relatif au cahier, casse
    // et « / » de bord ignorés) ; vide : aucun.
    QString forFolder(const QString &folder) const;

    // Remplacements seuls (sans fichier).
    static Note fill(const QString &text, const QString &title, const QDateTime &now);
    // Chemin absolu de folder dans le cahier ; vide s'il en sort (« .. », lien).
    QString folderPath(const QString &folder) const;

private:
    QString m_notebook;
};
