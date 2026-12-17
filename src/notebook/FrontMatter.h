#pragma once

// En-tête YAML d'une note (entre deux « --- ») : lire ses propriétés, et en changer une sans
// toucher au reste du fichier. Compris : « clé: valeur », « clé: [a, b] », et les listes de
// « - a ». Ce qui est plus compliqué (texte sur plusieurs lignes, commentaires, objets) est
// laissé intact, et refusé en écriture.

#include <QList>
#include <QString>

#include <optional>
#include <utility>

namespace FrontMatter {

using Properties = QList<std::pair<QString, QString>>;   // dans l'ordre ; liste : « a, b »

// Début du corps de la note ; 0 : pas d'en-tête.
qsizetype end(const QString &text);
Properties read(const QString &text);
// Valeur d'une propriété, sans tenir compte de la casse du nom ; vide si elle manque.
QString value(const Properties &properties, const QString &key);

// Texte de la note avec la propriété changée, ou ajoutée en fin d'en-tête. Rien : propriété
// trop compliquée pour être réécrite sans risque.
std::optional<QString> set(const QString &text, const QString &key, const QString &value);

} // namespace FrontMatter
