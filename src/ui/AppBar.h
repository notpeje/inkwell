#pragma once

// Barre des applis, à gauche de la fenêtre : code, cahier, transferts, mail. Elle ne fait
// que demander ; MainWindow affiche l'appli puis appelle setCurrent.

#include "ui/AppButton.h"

#include <QWidget>

class AppBar : public QWidget
{
    Q_OBJECT

public:
    using App = AppButton::Icon;

    explicit AppBar(QWidget *parent = nullptr);

    void setCurrent(App app);
    App current() const { return m_current; }
    AppButton *button(App app) const;

Q_SIGNALS:
    void chosen(AppBar::App app);

private:
    QList<AppButton *> m_buttons;   // enfants Qt
    App m_current = App::Code;
};
