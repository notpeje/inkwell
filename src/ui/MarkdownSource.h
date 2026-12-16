#pragma once

// Markdown préparé pour Qt, qui ne connaît ni les commentaires HTML ni les ajouts de Pandoc.
// Hors du code seulement :
//   <!-- … -->              retiré (non fermé : laissé en texte)
//   ::: {.classe #id} … ::: repères DivOpen / DivClose, mis en forme par MarkdownBrowser
//   ![](a.png){width=8cm}   attributs retirés ; largeur gardée dans l'adresse (« a.png#w=302 »)
//   ```{.python .x}        langage seul : ```python
//   # Titre {#id}           attributs retirés, comme après un lien, du code ou [un texte]
// Qt supprime une image sans texte alternatif : un texte lui est donné.

#include <QChar>
#include <QString>

namespace MarkdownSource {

// Caractères réservés d'Unicode, jamais présents dans un texte (retirés s'il y en a). U+FDD0 et
// U+FDD1 sont pris : QTextDocument y voit des bords de cadre.
inline constexpr QChar DivOpen{0xFDD2};    // suivi du nom du bloc
inline constexpr QChar DivClose{0xFDD3};

QString prepare(const QString &markdown);

// Largeur en pixels demandée par le fragment d'une adresse préparée, pour une page de
// pageWidth pixels ; 0 : aucune.
int imageWidth(const QString &fragment, int pageWidth);

} // namespace MarkdownSource
