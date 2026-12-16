#pragma once

// Fonctions et classes d'un fichier Python ou Bash, trouvées ligne par ligne, sans serveur
// ni analyse complète. Chaînes sur plusieurs lignes (Python) et heredocs (Bash) sont sautés.

#include <QList>
#include <QString>

class SymbolList
{
public:
    struct Symbol
    {
        QString name;
        QString container;   // « Classe.methode » qui l'entoure ; vide au premier niveau
        int line = 0;        // depuis 0
        int column = 0;      // début du nom, en caractères
        bool operator==(const Symbol &) const = default;
    };

    static bool supports(const QString &language);
    // Symboles dans l'ordre du texte ; vide si le langage n'est pas géré.
    static QList<Symbol> parse(const QString &language, const QString &text);
};
