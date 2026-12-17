#pragma once

// Réduit une capture à 256 couleurs : fichiers trois fois plus petits, sans différence visible.
// Le résultat ne dépend que de l'image (pas d'ordre de hachage), pour comparer deux captures.

#include <QImage>

namespace PaletteReducer {

QImage reduce(const QImage &image);

}
