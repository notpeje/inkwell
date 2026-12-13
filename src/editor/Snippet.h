#pragma once

// Corps d'un snippet, syntaxe TextMate reprise par Pulsar (et VS Code) :
//   $1, $2…          champs parcourus avec Tab ; $0 : position finale
//   ${1:défaut}      champ avec texte par défaut, qui peut contenir d'autres champs
//                    (« ${3:, '${4:message}'} »)
//   $1 répété        miroir : reçoit le défaut du champ 1 et se modifie avec lui
//   \$  \}  \\       caractères littéraux
//   $NOM, ${NOM:x}   variable : non gérée, remplacée par son défaut (ou rien)
//   ${1/re/fmt/}     transformation : non gérée, traitée comme un miroir de $1
// Dans le texte produit, chaque tabulation du corps devient un niveau d'indentation de
// l'éditeur et chaque saut de ligne reprend l'indentation de la ligne du snippet.
// Un « $ » ou une accolade mal formés restent tels quels.

#include <QList>
#include <QString>

class Snippet
{
public:
    // Champ du texte produit ; positions en caractères (QString), pas en octets.
    struct Field
    {
        int index = 0;
        int start = 0;
        int length = 0;
        int parent = -1;   // indice (dans fields) du champ qui contient celui-ci, -1 si aucun
        bool operator==(const Field &) const = default;
    };

    struct Format
    {
        QString indentUnit = QStringLiteral("\t");   // remplace chaque « \t » du corps
        QString newline = QStringLiteral("\n");      // fin de ligne + indentation de la ligne
    };

    struct Expansion
    {
        QString text;
        QList<Field> fields;   // dans l'ordre du texte (un champ englobant avant ceux qu'il contient)
    };

    static Expansion expand(const QString &body, const Format &format);
    static Expansion expand(const QString &body) { return expand(body, Format{}); }
};
