#pragma once

// Thèmes intégrés : One Dark et One Light (ceux d'Atom), ceux d'Inkwell (Encre, Papier,
// Braise, Vice, Cahier, Agents, Minuit, Chocolat, Sous-bois), puis des classiques sombres
// (Dracula, Monokai, Nord, Gruvbox Dark, Solarized Dark, Tokyo Night) et clairs
// (GitHub Light, Gruvbox Light, Solarized Light).
//
// Le thème se règle par la clé « theme » de config.json, dont le commentaire (configHelp)
// liste chaque identifiant avec un lien qui montre le thème ; le menu de la barre d'état
// (ThemeIndicator) écrit cette même clé.
// Chaque thème est construit à la demande (quelques couleurs, rien de chargé au démarrage).

#include "editor/Theme.h"

#include <QByteArray>
#include <QStringList>

class ThemeCatalog
{
public:
    // Identifiants, dans l'ordre de la liste : « dark », « light », sombres, clairs.
    static QStringList ids();
    static bool contains(const QString &id);
    // Thème par défaut (clé « theme » absente ou inconnue) : Minuit.
    static QString defaultId();
    // Thème de cet identifiant ; inconnu : le thème par défaut.
    static Theme byId(const QString &id);
    // Lignes de commentaire de config.json (indentées de deux espaces) : un thème par
    // ligne, identifiant entre guillemets, nom, sombre ou clair, lien.
    static QByteArray configHelp();
};
