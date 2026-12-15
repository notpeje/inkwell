#pragma once

// Police du code (éditeur, terminal, diffs, résultats) quand config.json n'en impose pas :
// JetBrains Mono si elle est installée, sinon la police à chasse fixe du système.

#include <QFont>
#include <QString>

namespace CodeFont {

// family : réglage de config.json ; vide = choix par défaut. size en points (0 : celle du système).
QFont font(const QString &family = {}, int size = 0);

// La même sans ligatures, pour le terminal (« --> » y reste trois caractères). Seule
// JetBrains Mono a une variante connue (NL) ; les autres polices sont rendues telles quelles.
QFont withoutLigatures(const QFont &font);

// Pixels à ajouter à chaque ligne de l'éditeur pour que l'interligne soit le même avec
// toutes les polices : certaines sont déjà aérées, d'autres non.
int extraLineSpacing(const QFont &font);

} // namespace CodeFont
