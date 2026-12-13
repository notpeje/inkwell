#pragma once

// Infobulle de texte brut. Qt affiche une infobulle en HTML dès que sa première ligne
// contient une balise : un nom de branche, un chemin ou une ligne de fichier venus du
// projet (« <img src=…> », « <a href=…> ») seraient interprétés.

#include <QString>

class ToolTip
{
public:
    // text tel quel (retours à la ligne gardés), forcé en HTML échappé ; vide reste vide.
    static QString plain(const QString &text);
};
