#include "ui/AppColorIndicator.h"

#include "ui/AppColorMenu.h"

AppColorIndicator::AppColorIndicator(QWidget *parent)
    : StatusItem(parent)
{
    setToolTip(tr("Couleur de l'appli : cliquer pour en changer"));
    setClickable(true);
    connect(this, &StatusItem::clicked, this, &AppColorIndicator::showMenu);
}

void AppColorIndicator::setColor(AppColor::App app, const QString &value)
{
    m_app = app;
    m_value = value;
    setText(AppColor::displayName(value));
}

AppColorMenu *AppColorIndicator::showMenu()
{
    auto *menu = new AppColorMenu(m_app, m_value, this);
    // L'appli du menu, même si une autre est affichée entre-temps.
    connect(menu, &AppColorMenu::colorChosen, this, [this, app = m_app](const QString &value) { Q_EMIT colorChosen(app, value); });
    connect(menu, &AppColorMenu::customRequested, this, [this, app = m_app] { Q_EMIT customRequested(app); });
    // Au-dessus de l'élément : la barre d'état est en bas de la fenêtre.
    menu->popup(mapToGlobal(QPoint(0, 0)) - QPoint(0, menu->sizeHint().height()));
    return menu;
}
