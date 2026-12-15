#pragma once

// Bouton ☰ : ouvre le menu de la fenêtre, à la place d'une barre de menus. Trois traits
// dessinés (aucune police ni icône du bureau), fond en pastille au survol.

#include <QAbstractButton>

class QMenu;

class MenuButton : public QAbstractButton
{
    Q_OBJECT

public:
    // menu : non propriétaire.
    explicit MenuButton(QMenu *menu, QWidget *parent = nullptr);

    QSize sizeHint() const override { return {30, 30}; }
    // Ouvre le menu sous le bouton.
    void popup();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QMenu *m_menu;
};
