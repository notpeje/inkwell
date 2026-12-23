#pragma once

// Couleur de l'appli affichée (cahier, transferts, mail) dans la barre d'état, à la place du
// thème du code ; clic (ou app:color) : menu des couleurs, comme ThemeIndicator.
// Ne change rien lui-même : la fenêtre écrit le choix dans config.json.

#include "editor/AppColor.h"
#include "ui/StatusItem.h"

class AppColorMenu;

class AppColorIndicator : public StatusItem
{
    Q_OBJECT

public:
    explicit AppColorIndicator(QWidget *parent = nullptr);

    void setColor(AppColor::App app, const QString &value);
    // Ouvre le menu au-dessus de l'élément ; détruit à sa fermeture.
    AppColorMenu *showMenu();

Q_SIGNALS:
    // Une autre couleur que celle en place.
    void colorChosen(AppColor::App app, const QString &value);
    // « Autre couleur… ».
    void customRequested(AppColor::App app);

private:
    AppColor::App m_app = AppColor::App::Notebook;
    QString m_value;
};
