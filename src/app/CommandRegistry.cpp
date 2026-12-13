#include "app/CommandRegistry.h"

#include <QAction>
#include <QMenu>
#include <QtDebug>

CommandRegistry::CommandRegistry(QObject *parent)
    : QObject(parent)
{
}

QAction *CommandRegistry::add(const QString &id, const QString &title, std::function<void()> handler)
{
    if (id.isEmpty() || m_actions.contains(id)) {
        qWarning("CommandRegistry : identifiant vide ou en double : %s", qUtf8Printable(id));
        return nullptr;
    }
    auto *action = new QAction(title, this);
    action->setObjectName(id);
    action->setData(id);
    if (handler)
        connect(action, &QAction::triggered, this, [handler = std::move(handler)] { handler(); });
    m_ids << id;
    m_actions.insert(id, action);
    return action;
}

bool CommandRegistry::contains(const QString &id) const
{
    return m_actions.contains(id);
}

QAction *CommandRegistry::action(const QString &id) const
{
    return m_actions.value(id, nullptr);
}

QString CommandRegistry::title(const QString &id) const
{
    const QAction *a = action(id);
    return a ? a->text() : QString();
}

QList<QAction *> CommandRegistry::actions() const
{
    QList<QAction *> list;
    list.reserve(m_ids.size());
    for (const QString &id : m_ids)
        list << m_actions.value(id);
    return list;
}

bool CommandRegistry::run(const QString &id) const
{
    QAction *a = action(id);
    if (!a || !a->isEnabled())
        return false;
    a->trigger();
    return true;
}

void CommandRegistry::fillMenu(QMenu *menu, const QStringList &ids) const
{
    for (const QString &id : ids) {
        if (id == QLatin1String("-")) {
            menu->addSeparator();
        } else if (QAction *a = action(id)) {
            menu->addAction(a);
        } else {
            qWarning("CommandRegistry : commande inconnue dans un menu : %s", qUtf8Printable(id));
        }
    }
}
