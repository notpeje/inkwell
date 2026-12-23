#pragma once

// Texte d'un JSON commenté, sans le reformater : commentaires ôtés, place d'une valeur.

#include <QByteArray>

namespace JsonText {

// Partie d'un texte ; start = -1 : absente.
struct Span
{
    qsizetype start = -1;
    qsizetype length = 0;
};

// Remplace les commentaires // et /* */ (hors chaînes) par des espaces ; les retours
// à la ligne et les positions sont conservés pour les messages d'erreur.
QByteArray stripComments(const QByteArray &json);

// Valeur (guillemets compris) de la clé de premier niveau dans un JSON valide, sans
// commentaires, objets et listes compris. Clé répétée : la dernière, comme QJsonDocument.
Span rootValue(const QByteArray &json, const QByteArray &key);

} // namespace JsonText
