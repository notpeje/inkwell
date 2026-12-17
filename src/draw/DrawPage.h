#pragma once

// Page de dessin : la barre d'outils et la feuille. Ne connaît ni fichier ni onglet.

#include "editor/Theme.h"

#include <QList>
#include <QWidget>

#include <functional>

class DrawCanvas;
class QActionGroup;
class QMenu;
class QToolBar;

class DrawPage : public QWidget
{
    Q_OBJECT

public:
    explicit DrawPage(QWidget *parent = nullptr);

    DrawCanvas *canvas() const { return m_canvas; }
    // La feuille prend le fond du thème ; le bouton de la barre la passe en clair ou sombre.
    void setTheme(const Theme &theme);
    // Commande de la fenêtre (core:undo…) appliquée au dessin ; faux si elle n'y a pas de sens.
    bool runCommand(const QString &id);
    // Tout le dessin dans la fenêtre, dès que la page est affichée.
    void fitWhenShown();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void buildMenu();
    void buildToolBar();
    void applyColors();
    void syncTool();

    DrawCanvas *m_canvas;
    QToolBar *m_bar;
    QMenu *m_menu;
    QActionGroup *m_tools;
    QList<std::function<void(const QColor &)>> m_iconUpdates;   // reprises à chaque thème
    Theme m_theme = Theme::dark();
    bool m_flipped = false;   // feuille à l'inverse du thème (claire sur thème sombre…)
    bool m_fitPending = false;
};
