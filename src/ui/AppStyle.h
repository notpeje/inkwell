#pragma once

// Style de l'application : Fusion (qui suit la palette du thème), avec les éléments les plus
// visibles redessinés à plat :
//   - onglets en pastilles ; croix de fermeture fine (Fusion prend celle du thème d'icônes du
//     bureau, souvent rouge vif) sur l'onglet courant, ou au survol pour les autres ;
//   - barres de défilement fines, sans flèches ;
//   - menus, champs et boutons plats, arrondis ; barre d'état sans fond ni filet ;
//   - séparateurs invisibles, chevrons des arborescences.
//
// Une vue marquée par setAiry a des lignes plus hautes et dessine elle-même sa sélection.

#include <QProxyStyle>

class AppStyle : public QProxyStyle
{
    Q_OBJECT

public:
    AppStyle();

    // Vue aérée : lignes hautes, fond de sélection laissé à la vue (FileTree).
    static void setAiry(QWidget *view);
    // Place laissée à gauche des onglets d'un QTabWidget (px).
    static void setTabInset(QWidget *tabs, int inset);
    // Onglet courant atténué : barre d'une colonne qui n'est pas active.
    static void setTabsDimmed(QWidget *tabBar, bool dimmed);
    // Mélange de deux couleurs ; ratio : part de over.
    static QColor blend(const QColor &under, const QColor &over, qreal ratio);

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget = nullptr) const override;
    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget = nullptr) const override;
    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
                            const QWidget *widget = nullptr) const override;
    QRect subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl,
                         const QWidget *widget = nullptr) const override;
    QRect subElementRect(SubElement element, const QStyleOption *option,
                         const QWidget *widget = nullptr) const override;
    QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size,
                           const QWidget *widget = nullptr) const override;
    int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override;

private:
    void drawTabClose(const QStyleOption *option, QPainter *painter, const QWidget *widget) const;
};
