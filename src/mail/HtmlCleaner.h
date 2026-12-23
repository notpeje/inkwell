#pragma once

// Réduit le HTML d'un mail à ce qui sert à en tirer le texte, avant de le confier à Qt :
// QTextDocument met un temps démesuré sur des balises imbriquées par milliers. La sortie est
// réécrite balise par balise, pour que Qt voie exactement l'imbrication comptée ici. Pur.

#include <QString>

class HtmlCleaner
{
public:
    static constexpr int MaxDepth = 60;

    // Balises de structure, liens et styles en ligne gardés ; le texte l'est toujours, même
    // au-delà de MaxDepth.
    static QString clean(const QString &html);
};
