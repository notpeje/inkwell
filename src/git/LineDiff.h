#pragma once

// Différences entre deux textes, ligne à ligne (algorithme de Myers). Pur.
//
// Les textes sont découpés par split : « a\n » donne [« a », « »], l'élément vide final
// portant le saut de ligne. Trop de différences (MaxEdits) : un seul gros bloc, exact mais
// pas minimal, plutôt qu'un calcul sans fin.

#include <QList>
#include <QString>
#include <QStringList>

class LineDiff
{
public:
    static constexpr int MaxEdits = 1000;

    // Lignes [oldStart, +oldCount[ de l'ancien texte remplacées par [newStart, +newCount[.
    struct Hunk
    {
        int oldStart = 0;
        int oldCount = 0;
        int newStart = 0;
        int newCount = 0;
        bool operator==(const Hunk &) const = default;
    };

    // Lignes sans leur fin (\n ou \r\n : une fin de ligne convertie n'est pas une différence).
    static QStringList split(const QString &text);
    static QList<Hunk> compute(const QStringList &before, const QStringList &after);
};
