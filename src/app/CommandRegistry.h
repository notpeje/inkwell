#pragma once

// Registre des commandes : chaque fonction de l'éditeur est une action nommée par un
// identifiant stable (« core:save », « tree-view:toggle »…), à la manière d'Atom.
// Le registre est le pivot : les menus, la palette (CommandPalette) et KeymapManager ne
// connaissent que les identifiants. Chaque commande est portée par une QAction,
// enfant du registre ; c'est KeymapManager qui lui pose ses raccourcis.

#include <QHash>
#include <QObject>
#include <QStringList>

#include <functional>

class QAction;
class QMenu;

class CommandRegistry : public QObject
{
    Q_OBJECT

public:
    explicit CommandRegistry(QObject *parent = nullptr);

    // Enregistre une commande. nullptr si l'identifiant est vide ou déjà pris.
    QAction *add(const QString &id, const QString &title, std::function<void()> handler);

    bool contains(const QString &id) const;
    // nullptr si l'identifiant est inconnu.
    QAction *action(const QString &id) const;
    QString title(const QString &id) const;
    // Identifiants dans l'ordre d'enregistrement.
    QStringList ids() const { return m_ids; }
    QList<QAction *> actions() const;

    // Lance la commande ; false si elle est inconnue ou désactivée.
    bool run(const QString &id) const;

    // Ajoute au menu les commandes données, dans l'ordre ; « - » insère un séparateur.
    // Un identifiant inconnu est ignoré (avertissement dans le journal Qt).
    void fillMenu(QMenu *menu, const QStringList &ids) const;

private:
    QStringList m_ids;
    QHash<QString, QAction *> m_actions;   // enfants Qt du registre
};
