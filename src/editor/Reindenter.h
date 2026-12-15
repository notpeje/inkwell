#pragma once

// Réindentation d'un texte source : calcule les blancs de début de ligne, sans éditeur.
// Selon le langage, d'après les blocs (accolades, mots-clés, balises) ou, quand
// l'indentation porte le sens (Python, YAML), en régularisant les niveaux existants.
// Le reste de chaque ligne n'est jamais modifié.

#include <QByteArray>
#include <QList>
#include <QString>

class Reindenter
{
public:
    // Nature d'un caractère, tirée de la coloration.
    enum Kind : char {
        Code = 'c',
        String = 's',
        LineComment = 'm',
        BlockComment = 'b',
    };

    struct Line
    {
        QByteArray text;        // UTF-8, sans fin de ligne
        QByteArray kinds;       // un Kind par octet (ignoré pour HTML, XML, YAML, CMake)
        char startsIn = Code;   // String ou BlockComment : ouvert sur une ligne d'avant
    };

    struct Options
    {
        QString language;       // identifiant de LexerFactory
        int width = 4;          // largeur d'un niveau et d'une tabulation
        bool useTabs = false;
    };

    // Lignes first à last comprises.
    struct Span
    {
        qsizetype first;
        qsizetype last;
    };

    enum class Status {
        Done,
        Unsupported,   // langage sans règle de réindentation
        Ambiguous,     // structure incertaine : ne rien changer
    };

    struct Result
    {
        Status status = Status::Done;
        QList<QByteArray> indents;   // blancs de début de chaque ligne (Done seulement)
    };

    static bool supports(const QString &language);
    // Seules les lignes de spans changent ; spans vide : tout le texte.
    static Result reindent(const QList<Line> &lines, const Options &options, const QList<Span> &spans = {});
};
