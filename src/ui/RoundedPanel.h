#pragma once

// Panneau flottant : un widget de la fenêtre (arbre, onglets, pages de droite…) posé sur un
// fond plus sombre, avec des coins arrondis.
//
// Les coins sont quatre petits masques de la couleur du fond, posés sur le widget : QScintilla
// et les vues de Qt peignent des rectangles pleins, et un masque de région (setMask) ne serait
// pas lissé. Ils laissent passer la souris et ne se redessinent qu'avec ce qu'ils couvrent.

#include <QPalette>
#include <QWidget>

class RoundedPanel : public QWidget
{
    Q_OBJECT

public:
    static constexpr int Radius = 12;
    static constexpr int Gap = 10;   // espace entre les panneaux

    // Arrondit panel. role : couleur de fond donnée au widget ; NoRole : il garde la sienne.
    static void install(QWidget *panel, QPalette::ColorRole role = QPalette::Base);

    // Fond de la fenêtre derrière les panneaux, d'après la palette de l'application : plus
    // sombre que les panneaux, sans trancher.
    static QColor backdrop();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    RoundedPanel(QWidget *panel, Qt::Corner corner);
    void place();

    Qt::Corner m_corner;
};
