#include "app/AppSpace.h"

#include "ui/MenuButton.h"

AppSpace::AppSpace(QMenu *menu, QWidget *parent)
    : QWidget(parent)
    , m_menuButton(new MenuButton(menu, this))
{
}
