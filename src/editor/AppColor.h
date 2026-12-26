#pragma once

// Couleur d'une appli (cahier, agents), à part des thèmes de code : une couleur
// « #rrggbb » dont on tire toutes les nuances de la fenêtre, ou l'identifiant d'un thème de
// ThemeCatalog (les couleurs d'origine en sont). Le thème du code n'accepte pas de couleur.

#include "editor/Theme.h"

#include <QList>
#include <QString>

class AppColor
{
public:
    // Applis dont la couleur se règle.
    enum class App { Notebook, Agents };

    struct Preset
    {
        QString name;
        QString value;   // « #rrggbb » ou identifiant de thème
    };

    // Couleurs proposées par le menu, sombres puis claires.
    static QList<Preset> presets();
    // Valeur d'origine de l'appli : le thème dessiné pour elle.
    static QString original(App app);
    // « #rrggbb » ou identifiant de thème.
    static bool isValid(const QString &value);
    // Couleur qui représente la valeur : elle-même, ou le fond du thème.
    static QColor color(const QString &value);
    // Nom affiché : celui de la couleur proposée, sinon le code de la couleur ou le nom du thème.
    static QString displayName(const QString &value);
    // Thème complet. Une couleur trop proche du texte est foncée (ou éclaircie) jusqu'à
    // rester lisible ; une couleur claire donne une appli claire.
    static Theme theme(const QString &value);
};
