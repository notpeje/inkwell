#include "ui/ThemeIndicator.h"

#include "editor/ThemeCatalog.h"

#include <QActionGroup>
#include <QMenu>

ThemeIndicator::ThemeIndicator(QWidget *parent)
    : StatusItem(parent)
{
    setToolTip(tr("Thème : cliquer pour en changer"));
    setClickable(true);
    connect(this, &StatusItem::clicked, this, &ThemeIndicator::showMenu);
}

void ThemeIndicator::setTheme(const QString &id)
{
    m_id = id;
    setText(ThemeCatalog::byId(id).displayName);
}

QMenu *ThemeIndicator::showMenu()
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    auto *group = new QActionGroup(menu);   // un seul choix : pastilles rondes
    for (const bool dark : {true, false}) {
        if (!dark)
            menu->addSeparator();
        for (const QString &id : ThemeCatalog::ids()) {
            const Theme theme = ThemeCatalog::byId(id);
            if (theme.isDark != dark)
                continue;
            QAction *action = menu->addAction(theme.displayName);
            action->setData(id);
            action->setActionGroup(group);
            action->setCheckable(true);
            action->setChecked(id == m_id);
            connect(action, &QAction::triggered, this, [this, id] {
                if (id != m_id)
                    Q_EMIT themeChosen(id);
            });
        }
    }
    // Au-dessus de l'élément : la barre d'état est en bas de la fenêtre.
    menu->popup(mapToGlobal(QPoint(0, 0)) - QPoint(0, menu->sizeHint().height()));
    return menu;
}
