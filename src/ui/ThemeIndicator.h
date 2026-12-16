#pragma once

// Nom du thème dans la barre d'état ; clic (ou theme-selector:show) : menu des thèmes,
// sombres puis clairs. Le menu est créé à chaque ouverture, rien n'est gardé.
// Ne change rien lui-même : themeChosen, la fenêtre écrit le choix dans config.json.

#include "ui/StatusItem.h"

class QMenu;

class ThemeIndicator : public StatusItem
{
    Q_OBJECT

public:
    explicit ThemeIndicator(QWidget *parent = nullptr);

    // Thème appliqué (identifiant de ThemeCatalog), coché dans le menu.
    void setTheme(const QString &id);
    // Ouvre le menu au-dessus de l'élément ; détruit à sa fermeture.
    QMenu *showMenu();

Q_SIGNALS:
    // Un autre thème que celui en place.
    void themeChosen(const QString &id);

private:
    QString m_id;
};
