#pragma once

// Langage d'un fichier (extension, nom, ligne « #! ») et lexer QScintilla correspondant,
// avec la syntaxe de commentaire du langage (utilisée par « commenter » à l'étape 5).
// Les lexers sont créés à la demande, par l'éditeur qui en a besoin.

#include <QString>
#include <QStringList>

class QObject;
class QsciLexer;

class LexerFactory
{
public:
    struct Language
    {
        QString id;              // « python », « cpp »…
        QString name;            // nom affiché
        QString lineComment;     // vide si le langage n'en a pas
        QString blockStart;
        QString blockEnd;
    };

    // Identifiant du langage d'un fichier ; vide pour du texte brut.
    // firstLine sert aux scripts sans extension (« #!/usr/bin/env python3 »).
    static QString languageForFile(const QString &path, const QString &firstLine = {});
    // Description d'un langage ; nullptr si l'identifiant est inconnu.
    static const Language *language(const QString &id);
    static QStringList languageIds();
    // Nouveau lexer, enfant de parent ; nullptr pour un identifiant vide ou inconnu.
    static QsciLexer *createLexer(const QString &id, QObject *parent);
};
