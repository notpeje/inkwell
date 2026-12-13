#pragma once

// Style de l'application : Fusion (qui suit la palette du thème), avec quelques
// éléments redessinés pour rester sobres.
//
// Bouton de fermeture des onglets : Fusion prend l'icône « window-close » du thème
// d'icônes du bureau, souvent rouge vif (Xubuntu…). Il est remplacé par une croix fine
// de la couleur du texte : estompée au repos, nette avec un léger fond au survol.

#include <QProxyStyle>

class AppStyle : public QProxyStyle
{
    Q_OBJECT

public:
    AppStyle();

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget = nullptr) const override;
};
