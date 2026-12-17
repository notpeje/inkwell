#pragma once

// Motif de recherche sur du texte brut (QString), sans éditeur : sert à la recherche
// dans les fichiers, depuis un fil de fond. Mêmes options que TextSearch (casse, mot
// entier, regex) et même remplacement à la Pulsar ($1, $&…), sur QRegularExpression.
//
// Positions : unités UTF-16 du QString. Un objet ne fait que lire : utilisable depuis
// plusieurs fils à la fois.

#include "editor/TextSearch.h"

#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

class SearchPattern
{
public:
    struct Occurrence
    {
        qsizetype start = 0;
        qsizetype length = 0;
        QStringList captures;   // [0] le texte trouvé, puis les groupes (regex)
    };

    explicit SearchPattern(const TextSearch::Options &options);

    // Faux si le motif est vide ou si l'expression est invalide.
    bool isValid() const;
    QString errorString() const;
    const TextSearch::Options &options() const { return m_options; }

    // Occurrences dans l'ordre (au plus limit ; limit < 0 : sans limite), à partir de from.
    // gaveUp : expression trop coûteuse sur ce texte, abandonnée (limites de PCRE).
    QList<Occurrence> findAll(const QString &text, int limit = -1, qsizetype from = 0, bool *gaveUp = nullptr) const;
    // Texte de remplacement d'une occurrence (tel quel hors regex).
    QString replacementFor(const Occurrence &o, const QString &replacement) const;
    // Texte avec toutes les occurrences remplacées ; count reçoit leur nombre.
    QString replaceAll(const QString &text, const QString &replacement, int *count = nullptr) const;

private:
    TextSearch::Options m_options;
    QRegularExpression m_re;
};
