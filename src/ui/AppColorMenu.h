#pragma once

// Menu des couleurs d'une appli (AppColorIndicator) : pastilles,
// « Autre couleur… », couleur d'origine. Détruit à sa fermeture. Ne change rien lui-même :
// la fenêtre écrit le choix dans config.json.

#include "editor/AppColor.h"

#include <QMenu>

class AppColorMenu : public QMenu
{
    Q_OBJECT

public:
    // current : valeur en place, cochée.
    AppColorMenu(AppColor::App app, const QString &current, QWidget *parent);

Q_SIGNALS:
    // Une autre valeur que celle en place.
    void colorChosen(const QString &value);
    // « Autre couleur… ».
    void customRequested();

private:
    void addColor(const QString &name, const QString &value, const QString &current);
};
