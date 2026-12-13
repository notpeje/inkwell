#pragma once

// Snippets par langage : ceux fournis avec Inkwell (repris de Pulsar, dans les ressources
// :/snippets/<langage>.json, lus au premier besoin de chaque langage) et ceux de
// l'utilisateur (snippets.json à côté de config.json), qui s'ajoutent et remplacent un
// snippet fourni de même préfixe.
//
// Fichier perso, même forme que les .cson de Pulsar, en JSON avec commentaires :
//   { "python": { "Nom affiché": { "prefix": "cls", "body": "class ${1:Nom}:\n\t$0" } },
//     "*": { … pour tous les langages … } }
// Clés de langage : identifiants de LexerFactory (« python », « cpp »…), « text » pour le
// texte brut, « * » pour tous. « body » peut aussi être une liste de lignes (VS Code).
// JSON invalide : les snippets perso précédents restent en place, l'erreur est gardée.

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

class QJsonObject;

class SnippetLibrary
{
public:
    struct Entry
    {
        QString name;
        QString prefix;
        QString body;
        QString description;
        bool user = false;   // venu du fichier perso
    };

    // userPath : snippets.json de l'utilisateur ; vide : aucun.
    explicit SnippetLibrary(const QString &userPath = {});

    // snippets.json à côté de config.json.
    static QString pathNextTo(const QString &configPath);
    QString userPath() const { return m_userPath; }

    // Relit le fichier perso (absent : aucun snippet perso). false si illisible ou
    // invalide : les précédents sont gardés, lastError() explique.
    bool loadUser();
    QString lastError() const { return m_lastError; }
    QStringList warnings() const { return m_warnings; }
    // Crée le fichier perso, avec un exemple commenté, s'il n'existe pas.
    bool ensureUserFile(QString *error = nullptr) const;
    static QByteArray userTemplate();

    // Snippets d'un langage (« » = texte brut) : fournis, puis « * » et le langage du
    // fichier perso ; un préfixe n'apparaît qu'une fois (le dernier l'emporte).
    // Triés par préfixe.
    QList<Entry> snippets(const QString &language) const;
    // Snippet dont le préfixe termine textBefore (texte de la ligne avant le curseur) ;
    // un préfixe qui commence par une lettre doit commencer un mot. Le plus long gagne.
    // Rien si aucun.
    std::optional<Entry> matchBefore(const QString &language, const QString &textBefore) const;

    // Langages qui ont des snippets fournis.
    static QStringList builtinLanguages();
    // Lit un objet { nom : { prefix, body } } ; problèmes ajoutés à warnings.
    static QList<Entry> parseEntries(const QJsonObject &object, const QString &where, bool user,
                                     QStringList *warnings);

private:
    static QString key(const QString &language);
    const QList<Entry> &builtin(const QString &key) const;

    QString m_userPath;
    QString m_lastError;
    QStringList m_warnings;
    mutable QHash<QString, QList<Entry>> m_builtin;   // rempli à la demande
    QHash<QString, QList<Entry>> m_user;
};
